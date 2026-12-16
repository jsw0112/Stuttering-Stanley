#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

class StutterSamplerProcessor;

/** Any note on any channel triggers the loaded sample. */
struct StutterSound : public juce::SynthesiserSound
{
    bool appliesToNote (int) override    { return true; }
    bool appliesToChannel (int) override { return true; }
};

/**
    Plays the loaded sample, repitched relative to the Root note.

    With Stutter on, the voice plays a slice starting at the Start position and
    jumps back to it every "slice length" (measured in real time, so the stutter
    rate stays the same on every key). Each slice gets a short fade in/out so the
    repeats don't click; the Fade knob makes that fade longer for a softer gate.
*/
class StutterVoice : public juce::SynthesiserVoice
{
public:
    explicit StutterVoice (StutterSamplerProcessor& p) : processor (p) {}

    bool canPlaySound (juce::SynthesiserSound* s) override { return dynamic_cast<StutterSound*> (s) != nullptr; }
    void startNote (int midiNote, float velocity, juce::SynthesiserSound*, int pitchWheel) override;
    void stopNote (float velocity, bool allowTailOff) override;
    void pitchWheelMoved (int newValue) override;
    void controllerMoved (int, int) override {}
    void renderNextBlock (juce::AudioBuffer<float>& out, int startSample, int numSamples) override;
    void setCurrentPlaybackSampleRate (double newRate) override;

private:
    void updateRatio();
    static float hermite (const float* d, int size, double pos) noexcept;

    StutterSamplerProcessor& processor;
    juce::ADSR envelope;

    int note = 60;
    float velGain = 1.0f;
    double bendSemis = 0.0;
    double ratio = 1.0;          // source samples advanced per output sample
    double sourcePos = 0.0;      // read position in the sample
    double sliceStartPos = 0.0;  // where each stutter repeat restarts
    double sliceCounter = 0.0;   // output samples elapsed in the current slice
    bool stutterAtStart = true;
};
