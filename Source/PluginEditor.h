#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"

namespace Colours_
{
    const juce::Colour bg       { 0xff15171c };
    const juce::Colour panel    { 0xff1e2128 };
    const juce::Colour panelHi  { 0xff272b34 };
    const juce::Colour text     { 0xffe8e9ec };
    const juce::Colour dim      { 0xff8b909c };
    const juce::Colour accent   { 0xffff8a3d };   // orange
    const juce::Colour accent2  { 0xff3dd6c6 };   // teal
}

class StutterLookAndFeel : public juce::LookAndFeel_V4
{
public:
    StutterLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool over, bool down) override;
    juce::Label* createSliderTextBox (juce::Slider&) override;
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
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };
    void setupKnob (Knob&, const juce::String& paramID, const juce::String& name, juce::Colour colour);

    StutterSamplerProcessor& processor;
    StutterLookAndFeel lnf;

    WaveformView waveform;
    juce::TextButton loadButton { "LOAD SAMPLE" };
    juce::TextButton stutterButton { "STUTTER" }, syncButton { "SYNC" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> stutterAtt, syncAtt;

    Knob startKnob, divisionKnob, timeKnob, fadeKnob, attackKnob, releaseKnob, rootKnob, gainKnob;
    juce::Label statusLabel, sampleNameLabel;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::uint32 errorShownAt = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StutterSamplerEditor)
};
