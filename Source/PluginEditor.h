#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"

namespace Colours_
{
    const juce::Colour cream   { 0xfffff3dc };   // background
    const juce::Colour paper   { 0xfffffbf2 };   // cards
    const juce::Colour dots    { 0xffffe8c4 };
    const juce::Colour ink     { 0xff2d2346 };   // outlines + text
    const juce::Colour inkSoft { 0xff7a6f8f };
    const juce::Colour tomato  { 0xffff5e57 };
    const juce::Colour teal    { 0xff1fb5a8 };
    const juce::Colour sun     { 0xffffc23c };
    const juce::Colour grape   { 0xff8c6bff };
    const juce::Colour pink    { 0xffff8fb1 };
}

/** Playful "sticker" look: thick ink outlines, solid offset shadows, a cartoon font. */
class StanleyLookAndFeel : public juce::LookAndFeel_V4
{
public:
    StanleyLookAndFeel();

    static juce::Font cartoonFont (float height);
    static void drawSticker (juce::Graphics&, juce::Rectangle<float> r, float corner, juce::Colour fill,
                             float shadow = 4.0f, float outline = 2.5f);

    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool over, bool down) override;
    juce::Label* createSliderTextBox (juce::Slider&) override;
    void drawTooltip (juce::Graphics&, const juce::String& text, int width, int height) override;
};

//==============================================================================
/** Stanley: a skipping vinyl record with googly eyes. Jumps every time the stutter retriggers. */
class StanleyMascot : public juce::Component, private juce::Timer
{
public:
    explicit StanleyMascot (StutterSamplerProcessor&);
    void paint (juce::Graphics&) override;

private:
    void timerCallback() override;

    StutterSamplerProcessor& processor;
    juce::Random rng;
    int lastCount = 0;
    float bounce = 0.0f;       // 1 = just retriggered
    float busy = 0.0f;         // smoothed retrigger activity
    float spin = 0.0f;         // record rotation (radians)
    float bob = 0.0f;          // idle bob phase
    juce::Point<float> look;   // pupil offset
    juce::Point<float> lookTarget;
    int blinkFrames = 0;
    int framesToBlink = 120;
};

//==============================================================================
class WaveformView : public juce::Component,
                     public juce::FileDragAndDropTarget,
                     public juce::ChangeListener
{
public:
    explicit WaveformView (StutterSamplerProcessor&);
    ~WaveformView() override;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { dragOver = true; repaint(); }
    void fileDragExit (const juce::StringArray&) override              { dragOver = false; repaint(); }
    void filesDropped (const juce::StringArray& files, int, int) override;

    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void refreshOverlay();   // called by the editor's timer

    std::function<void (const juce::String&)> onStatus;

private:
    juce::Rectangle<float> waveArea() const;
    void setStartFromX (float x);

    StutterSamplerProcessor& processor;
    StutterSamplerProcessor::Overview overview;
    bool dragOver = false;
    bool draggingStart = false;
    float lastStart = -1.0f;
    double lastSlice = -1.0;
    bool lastStutter = true;
};

//==============================================================================
class StutterSamplerEditor : public juce::AudioProcessorEditor,
                             private juce::Timer
{
public:
    explicit StutterSamplerEditor (StutterSamplerProcessor&);
    ~StutterSamplerEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void openFileChooser();
    void setStatus (const juce::String& s, bool isError = false);

    struct Knob
    {
        juce::Slider slider { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow };
        juce::Label label;
        int cc = -1;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };
    void setupKnob (Knob&, const juce::String& paramID, const juce::String& name, juce::Colour colour, int cc);

    StutterSamplerProcessor& processor;
    StanleyLookAndFeel lnf;
    juce::TooltipWindow tooltips { this, 500 };

    StanleyMascot mascot;
    WaveformView waveform;
    juce::TextButton loadButton { "Load sample" };
    juce::TextButton stutterButton { "Stutter" }, syncButton { "Sync" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> stutterAtt, syncAtt;

    Knob startKnob, divisionKnob, timeKnob, fadeKnob, attackKnob, releaseKnob, rootKnob, gainKnob;
    juce::Label statusLabel, sampleNameLabel;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::uint32 errorShownAt = 0;
    juce::Rectangle<int> controlsCard;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StutterSamplerEditor)
};
