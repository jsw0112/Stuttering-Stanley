// Offline test: loads a generated sample, plays MIDI through the processor, checks the output.
#include <juce_audio_utils/juce_audio_utils.h>
#include "../Source/PluginProcessor.h"

using namespace juce;

struct FixedPlayHead : AudioPlayHead
{
    double bpm = 120.0;
    Optional<PositionInfo> getPosition() const override
    {
        PositionInfo p; p.setBpm (bpm); p.setIsPlaying (true); return p;
    }
};

static int failures = 0;
static void check (bool ok, const String& what)
{
    std::cout << (ok ? "  PASS  " : "  FAIL  ") << what << "\n";
    if (! ok) ++failures;
}

static void setParam (StutterSamplerProcessor& p, const char* id, float plainValue)
{
    auto* prm = p.apvts.getParameter (id);
    prm->setValueNotifyingHost (prm->convertTo0to1 (plainValue));
}

// Renders notes (note, startSec, lenSec) and returns the stereo output.
static AudioBuffer<float> render (StutterSamplerProcessor& p, std::vector<std::tuple<int, double, double>> notes,
                                  double totalSec, double sr = 48000.0, int block = 512)
{
    p.prepareToPlay (sr, block);
    const int total = (int) (totalSec * sr);
    AudioBuffer<float> out (2, total);
    out.clear();
    MidiBuffer all;
    for (auto [n, s, l] : notes)
    {
        all.addEvent (MidiMessage::noteOn (1, n, (uint8) 110), (int) (s * sr));
        all.addEvent (MidiMessage::noteOff (1, n), (int) ((s + l) * sr));
    }
    AudioBuffer<float> buf (2, block);
    for (int pos = 0; pos < total; pos += block)
    {
        const int num = jmin (block, total - pos);
        buf.setSize (2, num, false, false, true);
        MidiBuffer m;
        for (const auto meta : all)
            if (meta.samplePosition >= pos && meta.samplePosition < pos + num)
                m.addEvent (meta.getMessage(), meta.samplePosition - pos);
        p.processBlock (buf, m);
        for (int ch = 0; ch < 2; ++ch)
            out.copyFrom (ch, pos, buf, ch, 0, num);
    }
    return out;
}

static double estimateFreq (const AudioBuffer<float>& b, int s0, int s1, double sr)
{
    int crossings = 0;
    const float* d = b.getReadPointer (0);
    for (int i = s0 + 1; i < s1; ++i)
        if (d[i - 1] <= 0.0f && d[i] > 0.0f) ++crossings;
    return crossings / ((s1 - s0) / sr);
}

static void writeWav (const AudioBuffer<float>& b, double sr, const File& f)
{
    f.deleteFile();
    std::unique_ptr<OutputStream> os = std::make_unique<FileOutputStream> (f);
    WavAudioFormat wav;
    auto w = wav.createWriterFor (os, AudioFormatWriterOptions().withSampleRate (sr).withNumChannels (b.getNumChannels()).withBitsPerSample (24));
    w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
}

int main()
{
    ScopedJuceInitialiser_GUI init;
    const double sr = 48000.0;
    const auto dir = File::getCurrentWorkingDirectory().getChildFile ("test_out");
    dir.createDirectory();

    // Test sample: 2 s, 44.1 kHz, 220 Hz tone (A3) with a slow decay, stereo
    const double fileSr = 44100.0;
    AudioBuffer<float> sample (2, (int) (2.0 * fileSr));
    for (int i = 0; i < sample.getNumSamples(); ++i)
    {
        const float v = 0.8f * std::sin (2.0 * MathConstants<double>::pi * 220.0 * i / fileSr)
                        * std::exp (-0.5 * i / fileSr);
        sample.setSample (0, i, v);
        sample.setSample (1, i, v);
    }
    const auto sampleFile = dir.getChildFile ("tone220.wav");
    writeWav (sample, fileSr, sampleFile);

    StutterSamplerProcessor p;
    FixedPlayHead ph;
    p.setPlayHead (&ph);

    check (p.loadSampleFile (sampleFile).isEmpty(), "loads a WAV file");
    check (p.loadSampleFile (dir.getChildFile ("nope.wav")).isNotEmpty(), "missing file gives an error");

    // 1. Stutter off: root note plays at original pitch, one shot
    setParam (p, ParamIDs::stutter, 0.0f);
    {
        auto out = render (p, { { 60, 0.0, 1.0 } }, 1.2);
        const double f = estimateFreq (out, (int) (0.1 * sr), (int) (0.9 * sr), sr);
        check (std::abs (f - 220.0) < 2.0, "root note (C3) plays at original pitch: " + String (f, 1) + " Hz");
        auto out2 = render (p, { { 72, 0.0, 1.0 } }, 1.2);
        const double f2 = estimateFreq (out2, (int) (0.1 * sr), (int) (0.9 * sr), sr);
        check (std::abs (f2 - 440.0) < 3.0, "C4 plays an octave up: " + String (f2, 1) + " Hz");
        auto out3 = render (p, { { 55, 0.0, 1.0 } }, 1.2);
        const double f3 = estimateFreq (out3, (int) (0.1 * sr), (int) (0.9 * sr), sr);
        check (std::abs (f3 - 220.0 * std::pow (2.0, -5.0 / 12.0)) < 2.0, "G2 plays a fourth down: " + String (f3, 1) + " Hz");
        writeWav (out2, sr, dir.getChildFile ("oneshot_C4.wav"));
    }

    // 2. Stutter on, synced 1/16 at 120 BPM = 125 ms loop
    setParam (p, ParamIDs::stutter, 1.0f);
    setParam (p, ParamIDs::sync, 1.0f);
    p.pDivision->setValueNotifyingHost (p.pDivision->convertTo0to1 ((float) kDefaultDivision));
    setParam (p, ParamIDs::fade, 0.0f);
    check (std::abs (p.getSliceSeconds() - 0.125) < 1e-9, "1/16 at 120 BPM = 125 ms");
    {
        auto out = render (p, { { 60, 0.0, 1.5 } }, 1.8);
        // The tone decays across the file, so a stuttered note should repeat the
        // same 125 ms slice: compare RMS of successive slices.
        const int L = (int) (0.125 * sr);
        const float r1 = out.getRMSLevel (0, L * 2, L), r2 = out.getRMSLevel (0, L * 8, L);
        check (std::abs (r1 - r2) / r1 < 0.02f, "each repeat has the same level (" + String (r1, 4) + " vs " + String (r2, 4) + ")");
        // Waveform should be identical one loop apart
        float maxDiff = 0.0f;
        for (int i = L * 3 + 200; i < L * 4 - 200; ++i)
            maxDiff = jmax (maxDiff, std::abs (out.getSample (0, i) - out.getSample (0, i + L * 2)));
        check (maxDiff < 1e-3f, "audio repeats exactly every 125 ms (max diff " + String (maxDiff, 6) + ")");
        // Compare with no-stutter: at 1.0 s the one-shot is quieter (decayed)
        writeWav (out, sr, dir.getChildFile ("stutter_1-16_C3.wav"));

        // Higher note: loop length stays 125 ms (real time), pitch goes up
        auto hi = render (p, { { 67, 0.0, 1.5 } }, 1.8);
        float maxDiffHi = 0.0f;
        for (int i = L * 3 + 200; i < L * 4 - 200; ++i)
            maxDiffHi = jmax (maxDiffHi, std::abs (hi.getSample (0, i) - hi.getSample (0, i + L)));
        check (maxDiffHi < 1e-3f, "loop length stays 125 ms on G3 too");
        writeWav (hi, sr, dir.getChildFile ("stutter_1-16_G3.wav"));
    }

    // 3. Tempo follows the host
    ph.bpm = 90.0;
    { auto tmp = render (p, {}, 0.05); ignoreUnused (tmp); }
    check (std::abs (p.getSliceSeconds() - (60.0 / 90.0 * 0.25)) < 1e-9, "follows host tempo (90 BPM -> 166.7 ms)");
    ph.bpm = 120.0;

    // 4. Free mode in ms
    setParam (p, ParamIDs::sync, 0.0f);
    setParam (p, ParamIDs::time, 60.0f);
    check (std::abs (p.getSliceSeconds() - 0.060) < 1e-3, "free mode uses ms (" + String (p.getSliceSeconds() * 1000, 2) + " ms)");
    {
        auto out = render (p, { { 60, 0.0, 1.0 } }, 1.2);
        const int L = (int) std::round (p.getSliceSeconds() * sr);
        float maxDiff = 0.0f;
        for (int i = L * 5 + 200; i < L * 6 - 200; ++i)
            maxDiff = jmax (maxDiff, std::abs (out.getSample (0, i) - out.getSample (0, i + L * 3)));
        check (maxDiff < 2e-3f, "free-mode loop repeats every " + String (L) + " samples");
        writeWav (out, sr, dir.getChildFile ("stutter_free_60ms.wav"));
    }

    // 5. Start position: slice starting at 50% is quieter (tone decays)
    setParam (p, ParamIDs::sync, 1.0f);
    setParam (p, ParamIDs::start, 50.0f);
    {
        auto out = render (p, { { 60, 0.0, 0.5 } }, 0.6);
        const float r = out.getRMSLevel (0, 2000, 4000);
        const float expected = 0.8f * std::exp (-0.5f * 1.0f) * 0.7071f * std::pow (110.0f / 127.0f, 1.2f);
        check (std::abs (r - expected) / expected < 0.05f, "Start 50% begins mid-sample (rms " + String (r, 3) + ", expect " + String (expected, 3) + ")");
    }
    setParam (p, ParamIDs::start, 0.0f);

    // 6. Polyphony + no NaNs + release
    {
        auto out = render (p, { { 60, 0.0, 0.8 }, { 64, 0.0, 0.8 }, { 67, 0.1, 0.8 } }, 1.5);
        bool finite = true;
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < out.getNumSamples(); ++i)
                finite &= std::isfinite (out.getSample (ch, i));
        check (finite, "chord renders with no NaN/inf");
        check (out.getMagnitude (0, (int) (0.3 * sr), 1000) > 0.1f, "chord is audible");
        check (out.getMagnitude (0, (int) (1.3 * sr), 2000) < 1e-4f, "notes go silent after release");
        writeWav (out, sr, dir.getChildFile ("chord.wav"));
    }

    // 7. Clicks: with Fade 10% the slice boundaries should be smooth
    setParam (p, ParamIDs::fade, 10.0f);
    {
        auto out = render (p, { { 60, 0.0, 1.0 } }, 1.0);
        float maxJump = 0.0f;
        for (int i = 2000; i < (int) (0.9 * sr); ++i)
            maxJump = jmax (maxJump, std::abs (out.getSample (0, i) - out.getSample (0, i - 1)));
        // a 220 Hz sine at this level changes at most ~0.02 per sample
        check (maxJump < 0.03f, "no clicks at loop points (max step " + String (maxJump, 4) + ")");
    }

    // 8. MIDI CC moves the knobs
    {
        p.prepareToPlay (sr, 512);
        AudioBuffer<float> buf (2, 512);
        MidiBuffer m;
        m.addEvent (MidiMessage::controllerEvent (1, MidiCC::start, 64), 0);
        m.addEvent (MidiMessage::controllerEvent (1, MidiCC::gain, 127), 0);
        m.addEvent (MidiMessage::controllerEvent (1, MidiCC::attack, 0), 0);
        m.addEvent (MidiMessage::controllerEvent (1, MidiCC::fade, 127), 0);
        m.addEvent (MidiMessage::controllerEvent (1, MidiCC::release, 127), 0);
        setParam (p, ParamIDs::sync, 1.0f);
        m.addEvent (MidiMessage::controllerEvent (1, MidiCC::rate, 0), 0);
        p.processBlock (buf, m);
        check (std::abs (p.pStart->get() - 50.4f) < 0.5f, "CC4 sets Start (" + String (p.pStart->get(), 1) + " %)");
        check (std::abs (p.pGain->get() - 12.0f) < 0.05f, "CC11 sets Gain to max");
        check (p.pAttack->get() < 0.01f, "CC21 sets Attack");
        check (std::abs (p.pFade->get() - 100.0f) < 0.01f, "CC15 sets Fade");
        check (std::abs (p.pRelease->get() - 4000.0f) < 1.0f, "CC2 sets Release");
        check (p.pDivision->getIndex() == 0, "CC1 sets the synced Rate when Sync is on");
        setParam (p, ParamIDs::sync, 0.0f);
        MidiBuffer m2;
        m2.addEvent (MidiMessage::controllerEvent (1, MidiCC::rate, 127), 0);
        p.processBlock (buf, m2);
        check (std::abs (p.pTime->get() - 2000.0f) < 1.0f && p.pDivision->getIndex() == 0,
               "CC1 sets the ms Rate when Sync is off");
        setParam (p, ParamIDs::start, 0.0f);
        setParam (p, ParamIDs::gain, 0.0f);
    }

    // 9. State round trip (sample embedded in the project)
    {
        setParam (p, ParamIDs::time, 333.0f);
        MemoryBlock state;
        p.getStateInformation (state);
        sampleFile.moveFileTo (dir.getChildFile ("moved.wav")); // simulate the user moving the file

        StutterSamplerProcessor p2;
        p2.setStateInformation (state.getData(), (int) state.getSize());
        check (p2.getOverview().hasSample, "project reload restores the sample even after the file moved");
        check (std::abs (p2.pTime->get() - 333.0f) < 0.5f, "project reload restores knob settings");
        check (std::abs (p2.getOverview().lengthSeconds - 2.0) < 1e-3, "restored sample has the right length");
        dir.getChildFile ("state.b64").replaceWithText (state.toBase64Encoding());
        std::cout << "  state size: " << state.getSize() / 1024 << " KB for a 2 s stereo sample\n";
    }

    std::cout << (failures == 0 ? "\nALL TESTS PASSED\n" : "\nSOME TESTS FAILED\n");
    return failures == 0 ? 0 : 1;
}
