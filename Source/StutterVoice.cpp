#include "StutterVoice.h"
#include "PluginProcessor.h"

void StutterVoice::setCurrentPlaybackSampleRate (double newRate)
{
    SynthesiserVoice::setCurrentPlaybackSampleRate (newRate);
    if (newRate > 0)
        envelope.setSampleRate (newRate);
}

void StutterVoice::startNote (int midiNote, float velocity, juce::SynthesiserSound*, int pitchWheel)
{
    const auto* s = processor.getSampleForAudioThread();
    if (s == nullptr || s->buffer.getNumSamples() < 4)
    {
        clearCurrentNote();
        return;
    }

    note = midiNote;
    velGain = std::pow (juce::jlimit (0.0f, 1.0f, velocity), 1.2f);
    pitchWheelMoved (pitchWheel);

    sliceStartPos = (processor.pStart->get() / 100.0) * (s->buffer.getNumSamples() - 1);
    sourcePos = sliceStartPos;
    sliceCounter = 0.0;

    juce::ADSR::Parameters ep;
    ep.attack  = processor.pAttack->get() / 1000.0f;
    ep.decay   = 0.0f;
    ep.sustain = 1.0f;
    ep.release = processor.pRelease->get() / 1000.0f;
    envelope.setParameters (ep);
    envelope.reset();
    envelope.noteOn();
    processor.notifyRetrigger();
}

void StutterVoice::stopNote (float, bool allowTailOff)
{
    if (allowTailOff)
    {
        // pick up any release change made while the note was held
        auto ep = envelope.getParameters();
        ep.release = processor.pRelease->get() / 1000.0f;
        envelope.setParameters (ep);
        envelope.noteOff();
    }
    else
    {
        envelope.reset();
        clearCurrentNote();
    }
}

void StutterVoice::pitchWheelMoved (int newValue)
{
    bendSemis = ((newValue - 8192) / 8192.0) * 2.0; // +/- 2 semitones
}

void StutterVoice::updateRatio()
{
    const auto* s = processor.getSampleForAudioThread();
    const double outRate = getSampleRate() > 0 ? getSampleRate() : 44100.0;
    const double semis = (note - processor.pRoot->get()) + bendSemis;
    ratio = std::pow (2.0, semis / 12.0) * (s != nullptr ? s->sampleRate / outRate : 1.0);
}

float StutterVoice::hermite (const float* d, int size, double pos) noexcept
{
    const int i = (int) pos;
    const float t = (float) (pos - i);
    auto at = [d, size] (int k) { return d[juce::jlimit (0, size - 1, k)]; };
    const float y0 = at (i - 1), y1 = at (i), y2 = at (i + 1), y3 = at (i + 2);
    const float c1 = 0.5f * (y2 - y0);
    const float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
    const float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
    return ((c3 * t + c2) * t + c1) * t + y1;
}

void StutterVoice::renderNextBlock (juce::AudioBuffer<float>& out, int startSample, int numSamples)
{
    if (! isVoiceActive())
        return;

    const auto* s = processor.getSampleForAudioThread();
    if (s == nullptr || s->buffer.getNumSamples() < 4)
    {
        envelope.reset();
        clearCurrentNote();
        return;
    }

    updateRatio();

    const int len = s->buffer.getNumSamples();
    const int srcChans = s->buffer.getNumChannels();
    const float* srcL = s->buffer.getReadPointer (0);
    const float* srcR = s->buffer.getReadPointer (srcChans > 1 ? 1 : 0);

    const int outChans = out.getNumChannels();
    float* outL = out.getWritePointer (0);
    float* outR = outChans > 1 ? out.getWritePointer (1) : nullptr;

    const bool stutter = processor.pStutter->get();
    const double outRate = getSampleRate() > 0 ? getSampleRate() : 44100.0;
    const double sliceLen = juce::jmax (8.0, processor.getSliceSeconds() * outRate);

    // Fade: 0% = tight 16-sample anti-click ramp, 100% = fade across the whole slice (soft gate).
    const double fadeFrac = processor.pFade->get() / 100.0 * 0.5;
    const double fadeLen = juce::jmin (sliceLen * 0.5, juce::jmax (16.0, sliceLen * fadeFrac));
    const double startParamPos = (processor.pStart->get() / 100.0) * (len - 1);

    for (int i = 0; i < numSamples; ++i)
    {
        float sliceGain = 1.0f;

        if (stutter)
        {
            if (sliceCounter >= sliceLen)
            {
                sliceCounter = std::fmod (sliceCounter - sliceLen, sliceLen);
                sliceStartPos = startParamPos;   // Start changes apply at the next repeat
                sourcePos = sliceStartPos + sliceCounter * ratio;
                processor.notifyRetrigger();
            }

            const double fadeIn  = sliceCounter / fadeLen;
            const double fadeOut = (sliceLen - sliceCounter) / fadeLen;
            const double g = juce::jlimit (0.0, 1.0, juce::jmin (fadeIn, fadeOut));
            sliceGain = (float) (g * g * (3.0 - 2.0 * g)); // smoothstep
        }
        else if (sourcePos >= len - 1)
        {
            // one-shot reached the end of the sample
            envelope.reset();
            clearCurrentNote();
            return;
        }

        float l = 0.0f, r = 0.0f;
        if (sourcePos < len - 1)
        {
            l = hermite (srcL, len, sourcePos);
            r = (srcChans > 1) ? hermite (srcR, len, sourcePos) : l;
        }

        const float g = envelope.getNextSample() * sliceGain * velGain;
        const int idx = startSample + i;

        if (outR != nullptr)
        {
            outL[idx] += l * g;
            outR[idx] += r * g;
        }
        else
        {
            outL[idx] += 0.5f * (l + r) * g;
        }

        sourcePos += ratio;
        sliceCounter += 1.0;

        if (! envelope.isActive())
        {
            clearCurrentNote();
            return;
        }
    }
}
