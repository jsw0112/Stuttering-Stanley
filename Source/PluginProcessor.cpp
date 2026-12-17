#include "PluginProcessor.h"
#include "StutterVoice.h"

#if ! STUTTER_NO_EDITOR
 #include "PluginEditor.h"
#endif

namespace
{
    constexpr int kNumVoices = 16;
    constexpr double kMaxSampleSeconds = 600.0;   // refuse files longer than 10 minutes
    constexpr double kMaxEmbedSeconds  = 180.0;   // embed audio in the project if <= 3 minutes
    constexpr int kOverviewBins = 1200;

    juce::NormalisableRange<float> msRange (float lo, float hi, float centre)
    {
        juce::NormalisableRange<float> r (lo, hi);
        r.setSkewForCentre (centre);
        return r;
    }
}

StutterSamplerProcessor::StutterSamplerProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "StutterSampler", createLayout())
{
    formatManager.registerBasicFormats();

    pStutter  = dynamic_cast<juce::AudioParameterBool*>   (apvts.getParameter (ParamIDs::stutter));
    pSync     = dynamic_cast<juce::AudioParameterBool*>   (apvts.getParameter (ParamIDs::sync));
    pDivision = dynamic_cast<juce::AudioParameterChoice*> (apvts.getParameter (ParamIDs::division));
    pTime     = dynamic_cast<juce::AudioParameterFloat*>  (apvts.getParameter (ParamIDs::time));
    pStart    = dynamic_cast<juce::AudioParameterFloat*>  (apvts.getParameter (ParamIDs::start));
    pFade     = dynamic_cast<juce::AudioParameterFloat*>  (apvts.getParameter (ParamIDs::fade));
    pAttack   = dynamic_cast<juce::AudioParameterFloat*>  (apvts.getParameter (ParamIDs::attack));
    pRelease  = dynamic_cast<juce::AudioParameterFloat*>  (apvts.getParameter (ParamIDs::release));
    pRoot     = dynamic_cast<juce::AudioParameterInt*>    (apvts.getParameter (ParamIDs::root));
    pGain     = dynamic_cast<juce::AudioParameterFloat*>  (apvts.getParameter (ParamIDs::gain));

    for (int i = 0; i < kNumVoices; ++i)
        synth.addVoice (new StutterVoice (*this));
    synth.addSound (new StutterSound());
}

StutterSamplerProcessor::~StutterSamplerProcessor()
{
    const juce::SpinLock::ScopedLockType l (sampleLock);
    audioSample = nullptr;
}

juce::AudioProcessorValueTreeState::ParameterLayout StutterSamplerProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    auto msText = [] (float v, int) { return v < 1000.0f ? String (v, v < 10.0f ? 1 : 0) + " ms"
                                                         : String (v / 1000.0f, 2) + " s"; };
    auto pctText = [] (float v, int) { return String (v, 1) + " %"; };

    StringArray divNames;
    for (auto& d : kDivisions) divNames.add (d.name);

    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::stutter, 1 }, "Stutter", true));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::sync, 1 }, "Sync", true));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::division, 1 }, "Rate (Sync)",
                                                        divNames, kDefaultDivision));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::time, 1 }, "Rate (Free)",
                                                       msRange (5.0f, 2000.0f, 150.0f), 120.0f,
                                                       AudioParameterFloatAttributes().withStringFromValueFunction (msText)));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::start, 1 }, "Start",
                                                       NormalisableRange<float> (0.0f, 100.0f), 0.0f,
                                                       AudioParameterFloatAttributes().withStringFromValueFunction (pctText)));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::fade, 1 }, "Fade",
                                                       NormalisableRange<float> (0.0f, 100.0f), 10.0f,
                                                       AudioParameterFloatAttributes().withStringFromValueFunction (pctText)));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::attack, 1 }, "Attack",
                                                       msRange (0.0f, 2000.0f, 100.0f), 2.0f,
                                                       AudioParameterFloatAttributes().withStringFromValueFunction (msText)));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::release, 1 }, "Release",
                                                       msRange (1.0f, 4000.0f, 300.0f), 150.0f,
                                                       AudioParameterFloatAttributes().withStringFromValueFunction (msText)));
    layout.add (std::make_unique<AudioParameterInt> (ParameterID { ParamIDs::root, 1 }, "Root Note", 24, 96, 60,
                                                     AudioParameterIntAttributes().withStringFromValueFunction (
                                                         [] (int v, int) { return MidiMessage::getMidiNoteName (v, true, true, 3); })));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::gain, 1 }, "Gain",
                                                       NormalisableRange<float> (-36.0f, 12.0f, 0.1f), 0.0f,
                                                       AudioParameterFloatAttributes().withStringFromValueFunction (
                                                           [] (float v, int) { return String (v, 1) + " dB"; })));
    return layout;
}

//==============================================================================
void StutterSamplerProcessor::prepareToPlay (double sampleRate, int)
{
    synth.setCurrentPlaybackSampleRate (sampleRate);
    gainSmoothed.reset (sampleRate, 0.02);
    gainSmoothed.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pGain->get()));
}

bool StutterSamplerProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

double StutterSamplerProcessor::getSliceSeconds() const
{
    if (pSync->get())
    {
        const double bpm = juce::jlimit (20.0, 999.0, hostBpm.load());
        return 60.0 / bpm * kDivisions[juce::jlimit (0, kNumDivisions - 1, pDivision->getIndex())].beats;
    }
    return pTime->get() / 1000.0;
}

void StutterSamplerProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();

    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto bpm = pos->getBpm())
                if (*bpm > 0.0)
                    hostBpm.store (*bpm);

    applyMidiCC (midi);

    const juce::SpinLock::ScopedTryLockType lock (sampleLock);
    if (! lock.isLocked())
        return; // a new sample is being swapped in right now; skip this block

    if (sampleChanged.exchange (false))
        synth.allNotesOff (0, false);

    synth.renderNextBlock (buffer, midi, 0, buffer.getNumSamples());

    gainSmoothed.setTargetValue (juce::Decibels::decibelsToGain (pGain->get()));
    if (gainSmoothed.isSmoothing())
    {
        for (int i = 0; i < buffer.getNumSamples(); ++i)
        {
            const float g = gainSmoothed.getNextValue();
            for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
                buffer.getWritePointer (ch)[i] *= g;
        }
    }
    else
    {
        buffer.applyGain (gainSmoothed.getTargetValue());
    }
}

void StutterSamplerProcessor::applyMidiCC (const juce::MidiBuffer& midi)
{
    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        if (! m.isController())
            continue;

        juce::RangedAudioParameter* target = nullptr;
        switch (m.getControllerNumber())
        {
            case MidiCC::start:   target = pStart; break;
            case MidiCC::rate:    target = pSync->get() ? static_cast<juce::RangedAudioParameter*> (pDivision)
                                                        : static_cast<juce::RangedAudioParameter*> (pTime); break;
            case MidiCC::fade:    target = pFade; break;
            case MidiCC::attack:  target = pAttack; break;
            case MidiCC::release: target = pRelease; break;
            case MidiCC::gain:    target = pGain; break;
            default: break;
        }

        if (target != nullptr)
        {
            const float v = (float) m.getControllerValue() / 127.0f;
            if (std::abs (target->getValue() - v) > 1.0e-6f)
                target->setValueNotifyingHost (v); // knob follows the controller
        }
    }
}

//==============================================================================
bool StutterSamplerProcessor::isSupportedAudioFile (const juce::String& path) const
{
    return formatManager.findFormatForFileExtension (juce::File (path).getFileExtension()) != nullptr;
}

juce::String StutterSamplerProcessor::loadSampleFile (const juce::File& file)
{
    if (! file.existsAsFile())
        return "File not found: " + file.getFullPathName();

    std::unique_ptr<juce::AudioFormatReader> reader (formatManager.createReaderFor (file));
    if (reader == nullptr)
        return "Couldn't read \"" + file.getFileName() + "\" as audio.";

    return loadFromReader (*reader, file.getFileNameWithoutExtension(), file.getFullPathName());
}

juce::String StutterSamplerProcessor::loadFromReader (juce::AudioFormatReader& reader, const juce::String& name,
                                                      const juce::String& path)
{
    if (reader.sampleRate <= 0 || reader.lengthInSamples <= 0)
        return "That file has no audio in it.";

    if ((double) reader.lengthInSamples / reader.sampleRate > kMaxSampleSeconds)
        return "That file is longer than 10 minutes. Trim it and try again.";

    auto s = std::make_shared<LoadedSample>();
    const int chans = (int) juce::jmin (2u, reader.numChannels);
    const int len = (int) reader.lengthInSamples;
    s->buffer.setSize (chans, len);
    s->sampleRate = reader.sampleRate;
    reader.read (&s->buffer, 0, len, 0, true, chans > 1);

    installSample (std::move (s), name, path);
    return {};
}

void StutterSamplerProcessor::installSample (std::shared_ptr<LoadedSample> newSample, const juce::String& name,
                                             const juce::String& path)
{
    // Build the waveform overview
    Overview ov;
    ov.name = name;
    ov.hasSample = newSample != nullptr;
    if (newSample != nullptr)
    {
        const auto& b = newSample->buffer;
        const int len = b.getNumSamples();
        ov.fileSampleRate = newSample->sampleRate;
        ov.lengthSeconds = len / newSample->sampleRate;
        ov.peaks.assign (kOverviewBins, 0.0f);
        for (int bin = 0; bin < kOverviewBins; ++bin)
        {
            const int s0 = (int) ((int64_t) bin * len / kOverviewBins);
            const int s1 = juce::jmax (s0 + 1, (int) ((int64_t) (bin + 1) * len / kOverviewBins));
            float m = 0.0f;
            for (int ch = 0; ch < b.getNumChannels(); ++ch)
                m = juce::jmax (m, b.getMagnitude (ch, s0, juce::jmin (s1, len) - s0));
            ov.peaks[(size_t) bin] = m;
        }
    }

    std::shared_ptr<LoadedSample> old;
    {
        const juce::ScopedLock ol (overviewLock);
        old = ownedSample;
        ownedSample = newSample;
        overview = std::move (ov);
        samplePath = path;
        cachedEmbeddedData.clear();
    }
    {
        const juce::SpinLock::ScopedLockType l (sampleLock);
        audioSample = newSample.get();
        sampleChanged.store (true);
    }
    old.reset(); // freed here, never on the audio thread

    sendChangeMessage();
}

StutterSamplerProcessor::Overview StutterSamplerProcessor::getOverview() const
{
    const juce::ScopedLock ol (overviewLock);
    return overview;
}

//==============================================================================
juce::String StutterSamplerProcessor::encodeSampleAsFlacBase64 (const LoadedSample& s) const
{
    juce::MemoryBlock mb;
    {
        std::unique_ptr<juce::OutputStream> stream = std::make_unique<juce::MemoryOutputStream> (mb, false);
        juce::FlacAudioFormat flac;
        auto writer = flac.createWriterFor (stream, juce::AudioFormatWriterOptions()
                                                        .withSampleRate (s.sampleRate)
                                                        .withNumChannels (s.buffer.getNumChannels())
                                                        .withBitsPerSample (24));
        if (writer == nullptr)
            return {};
        writer->writeFromAudioSampleBuffer (s.buffer, 0, s.buffer.getNumSamples());
    }
    return mb.toBase64Encoding();
}

void StutterSamplerProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto xml = apvts.copyState().createXml();
    if (xml == nullptr)
        return;

    std::shared_ptr<LoadedSample> s;
    juce::String path, name, embedded;
    {
        const juce::ScopedLock ol (overviewLock);
        s = ownedSample;
        path = samplePath;
        name = overview.name;
        embedded = cachedEmbeddedData;
    }

    if (s != nullptr)
    {
        auto* sx = xml->createNewChildElement ("Sample");
        sx->setAttribute ("path", path);
        sx->setAttribute ("name", name);

        if (s->buffer.getNumSamples() / s->sampleRate <= kMaxEmbedSeconds)
        {
            if (embedded.isEmpty())
            {
                embedded = encodeSampleAsFlacBase64 (*s);
                const juce::ScopedLock ol (overviewLock);
                if (ownedSample == s)
                    cachedEmbeddedData = embedded;
            }
            sx->setAttribute ("flac", embedded);
        }
    }

    copyXmlToBinary (*xml, destData);
}

void StutterSamplerProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType()))
        return;

    std::unique_ptr<juce::XmlElement> sampleXml;
    if (auto* sx = xml->getChildByName ("Sample"))
    {
        sampleXml = std::make_unique<juce::XmlElement> (*sx);
        xml->removeChildElement (sx, true);
    }

    apvts.replaceState (juce::ValueTree::fromXml (*xml));

    if (sampleXml == nullptr)
        return;

    const auto path = sampleXml->getStringAttribute ("path");
    const auto name = sampleXml->getStringAttribute ("name");
    const auto flacB64 = sampleXml->getStringAttribute ("flac");

    // Prefer the audio embedded in the project, so moved/renamed files don't break it.
    if (flacB64.isNotEmpty())
    {
        juce::MemoryBlock mb;
        if (mb.fromBase64Encoding (flacB64))
        {
            juce::FlacAudioFormat flac;
            std::unique_ptr<juce::AudioFormatReader> reader (
                flac.createReaderFor (new juce::MemoryInputStream (std::move (mb)), true));
            if (reader != nullptr && loadFromReader (*reader, name, path).isEmpty())
            {
                const juce::ScopedLock ol (overviewLock);
                cachedEmbeddedData = flacB64;
                return;
            }
        }
    }

    if (path.isNotEmpty())
        loadSampleFile (juce::File (path));
}

//==============================================================================
bool StutterSamplerProcessor::hasEditor() const
{
   #if STUTTER_NO_EDITOR
    return false;
   #else
    return true;
   #endif
}

juce::AudioProcessorEditor* StutterSamplerProcessor::createEditor()
{
   #if STUTTER_NO_EDITOR
    return nullptr;
   #else
    return new StutterSamplerEditor (*this);
   #endif
}

#if ! STUTTER_NO_EDITOR
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new StutterSamplerProcessor();
}
#endif
