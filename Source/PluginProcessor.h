#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>

namespace ParamIDs
{
    inline constexpr auto stutter  = "stutter";
    inline constexpr auto sync     = "sync";
    inline constexpr auto division = "division";
    inline constexpr auto time     = "time";
    inline constexpr auto start    = "start";
    inline constexpr auto fade     = "fade";
    inline constexpr auto attack   = "attack";
    inline constexpr auto release  = "release";
    inline constexpr auto root     = "root";
    inline constexpr auto gain     = "gain";
}

/** Tempo-synced loop lengths offered by the Rate knob, in quarter-note beats. */
struct Division { const char* name; double beats; };
inline constexpr Division kDivisions[] = {
    { "1/1", 4.0 }, { "1/2", 2.0 }, { "1/4", 1.0 }, { "1/4T", 2.0 / 3.0 },
    { "1/8", 0.5 }, { "1/8T", 1.0 / 3.0 }, { "1/16", 0.25 }, { "1/16T", 1.0 / 6.0 },
    { "1/32", 0.125 }, { "1/64", 0.0625 }
};
inline constexpr int kNumDivisions = (int) (sizeof (kDivisions) / sizeof (kDivisions[0]));
inline constexpr int kDefaultDivision = 6; // 1/16

/** Fixed MIDI CC assignments for the knobs (so a hardware controller can play them). */
namespace MidiCC
{
    inline constexpr int start   = 4;
    inline constexpr int rate    = 1;   // controls the note-value Rate when Sync is on, the ms Rate when off
    inline constexpr int fade    = 15;
    inline constexpr int attack  = 21;
    inline constexpr int release = 2;
    inline constexpr int gain    = 11;
}

/** Audio data shared with the voices. Only swapped under StutterSamplerProcessor::sampleLock. */
struct LoadedSample
{
    juce::AudioBuffer<float> buffer;
    double sampleRate = 44100.0;
};

class StutterSamplerProcessor : public juce::AudioProcessor,
                                public juce::ChangeBroadcaster
{
public:
    StutterSamplerProcessor();
    ~StutterSamplerProcessor() override;

    //==============================================================================
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override;

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override  { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    //==============================================================================
    /** Loads an audio file (message thread). Returns an error message, or empty on success. */
    juce::String loadSampleFile (const juce::File& file);
    bool isSupportedAudioFile (const juce::String& path) const;
    juce::String getSupportedWildcards() const { return formatManager.getWildcardForAllFormats(); }

    /** Waveform overview for the editor. */
    struct Overview
    {
        std::vector<float> peaks;      // max |amplitude| per bin
        juce::String name;
        double lengthSeconds = 0.0;
        double fileSampleRate = 44100.0;
        bool hasSample = false;
    };
    Overview getOverview() const;

    /** Current loop length in seconds (from sync/free settings and host tempo). */
    double getSliceSeconds() const;
    double getHostBpm() const { return hostBpm.load(); }

    /** Counts note starts and stutter repeats (drives the mascot animation). */
    void notifyRetrigger() noexcept { retriggerCount.fetch_add (1, std::memory_order_relaxed); }
    int getRetriggerCount() const noexcept { return retriggerCount.load (std::memory_order_relaxed); }

    juce::AudioProcessorValueTreeState apvts;

    //==============================================================================
    // Used by the voices on the audio thread while sampleLock is held.
    const LoadedSample* getSampleForAudioThread() const noexcept { return audioSample; }

    juce::AudioParameterBool*   pStutter  = nullptr;
    juce::AudioParameterBool*   pSync     = nullptr;
    juce::AudioParameterChoice* pDivision = nullptr;
    juce::AudioParameterFloat*  pTime     = nullptr;
    juce::AudioParameterFloat*  pStart    = nullptr;
    juce::AudioParameterFloat*  pFade     = nullptr;
    juce::AudioParameterFloat*  pAttack   = nullptr;
    juce::AudioParameterFloat*  pRelease  = nullptr;
    juce::AudioParameterInt*    pRoot     = nullptr;
    juce::AudioParameterFloat*  pGain     = nullptr;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void applyMidiCC (const juce::MidiBuffer& midi);

    juce::String loadFromReader (juce::AudioFormatReader& reader, const juce::String& name, const juce::String& path);
    void installSample (std::shared_ptr<LoadedSample> newSample, const juce::String& name, const juce::String& path);
    juce::String encodeSampleAsFlacBase64 (const LoadedSample&) const;

    juce::AudioFormatManager formatManager;
    juce::Synthesiser synth;

    // Audio thread reads audioSample only while holding sampleLock.
    juce::SpinLock sampleLock;
    LoadedSample* audioSample = nullptr;
    std::atomic<bool> sampleChanged { false };
    std::atomic<double> hostBpm { 120.0 };
    std::atomic<int> retriggerCount { 0 };

    // Non-audio side (guarded by overviewLock). ownedSample keeps the audio data alive.
    mutable juce::CriticalSection overviewLock;
    std::shared_ptr<LoadedSample> ownedSample;
    Overview overview;
    juce::String samplePath;
    juce::String cachedEmbeddedData;

    juce::SmoothedValue<float> gainSmoothed;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StutterSamplerProcessor)
};
