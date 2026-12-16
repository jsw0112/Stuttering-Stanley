#include "PluginEditor.h"

using namespace juce;

//==============================================================================
StutterLookAndFeel::StutterLookAndFeel()
{
    setColour (Slider::textBoxTextColourId, Colours_::text);
    setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
    setColour (Slider::textBoxBackgroundColourId, Colours::transparentBlack);
    setColour (Label::textColourId, Colours_::text);
    setColour (TextButton::textColourOffId, Colours_::dim);
    setColour (TextButton::textColourOnId, Colours_::bg);
    setColour (ResizableWindow::backgroundColourId, Colours_::bg);
}

void StutterLookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos,
                                           float startAngle, float endAngle, Slider& s)
{
    const auto bounds = Rectangle<int> (x, y, w, h).toFloat().reduced (6.0f);
    const float radius = jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto centre = bounds.getCentre();
    const float lineW = jmax (3.0f, radius * 0.14f);
    const float arcR = radius - lineW * 0.5f;
    const float angle = startAngle + pos * (endAngle - startAngle);
    const auto fill = s.findColour (Slider::rotarySliderFillColourId);

    // knob body
    g.setColour (Colours_::panelHi);
    g.fillEllipse (Rectangle<float> (radius * 1.36f, radius * 1.36f).withCentre (centre));

    Path track;
    track.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, startAngle, endAngle, true);
    g.setColour (Colours_::bg.brighter (0.15f));
    g.strokePath (track, PathStrokeType (lineW, PathStrokeType::curved, PathStrokeType::rounded));

    Path value;
    value.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, startAngle, angle, true);
    g.setColour (s.isEnabled() ? fill : Colours_::dim);
    g.strokePath (value, PathStrokeType (lineW, PathStrokeType::curved, PathStrokeType::rounded));

    // pointer
    const float pr = radius * 0.62f;
    const Point<float> tip (centre.x + pr * std::sin (angle), centre.y - pr * std::cos (angle));
    const Point<float> base (centre.x + pr * 0.35f * std::sin (angle), centre.y - pr * 0.35f * std::cos (angle));
    g.setColour (Colours_::text);
    g.drawLine ({ base, tip }, jmax (2.0f, radius * 0.08f));
}

void StutterLookAndFeel::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool over, bool down)
{
    const auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    const bool on = b.getToggleState();
    auto c = on ? b.findColour (TextButton::buttonOnColourId) : Colours_::panelHi;
    if (over) c = c.brighter (0.08f);
    if (down) c = c.darker (0.1f);
    g.setColour (c);
    g.fillRoundedRectangle (r, 6.0f);
    if (! on)
    {
        g.setColour (Colours_::dim.withAlpha (0.35f));
        g.drawRoundedRectangle (r, 6.0f, 1.0f);
    }
}

void StutterLookAndFeel::drawButtonText (Graphics& g, TextButton& b, bool, bool)
{
    g.setFont (Font (FontOptions (13.0f, Font::bold)));
    g.setColour (b.getToggleState() ? Colours_::bg : Colours_::text);
    g.drawText (b.getButtonText(), b.getLocalBounds(), Justification::centred);
}

Label* StutterLookAndFeel::createSliderTextBox (Slider& s)
{
    auto* l = LookAndFeel_V4::createSliderTextBox (s);
    l->setFont (Font (FontOptions (12.5f)));
    l->setColour (Label::textColourId, Colours_::text);
    l->setColour (Label::backgroundColourId, Colours::transparentBlack);
    l->setColour (Label::outlineColourId, Colours::transparentBlack);
    return l;
}

//==============================================================================
WaveformView::WaveformView (StutterSamplerProcessor& p) : processor (p)
{
    processor.addChangeListener (this);
    overview = processor.getOverview();
    setMouseCursor (MouseCursor::IBeamCursor);
}

WaveformView::~WaveformView()
{
    processor.removeChangeListener (this);
}

void WaveformView::changeListenerCallback (ChangeBroadcaster*)
{
    overview = processor.getOverview();
    repaint();
}

void WaveformView::refreshOverlay()
{
    const float start = processor.pStart->get();
    const double slice = processor.getSliceSeconds();
    const bool stutter = processor.pStutter->get();
    if (std::abs (start - lastStart) > 1e-4f || std::abs (slice - lastSlice) > 1e-6 || stutter != lastStutter)
    {
        lastStart = start;
        lastSlice = slice;
        lastStutter = stutter;
        repaint();
    }
}

void WaveformView::paint (Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    g.setColour (Colours_::panel);
    g.fillRoundedRectangle (r, 10.0f);

    if (! overview.hasSample)
    {
        Path border;
        border.addRoundedRectangle (r.reduced (6.0f), 8.0f);
        Path dashed;
        const float dashes[] = { 6.0f, 5.0f };
        PathStrokeType (1.5f).createDashedStroke (dashed, border, dashes, 2);
        g.setColour (dragOver ? Colours_::accent2 : Colours_::dim.withAlpha (0.6f));
        g.fillPath (dashed);

        g.setColour (dragOver ? Colours_::accent2 : Colours_::dim);
        g.setFont (Font (FontOptions (17.0f, Font::bold)));
        g.drawText (dragOver ? "Drop to load" : "Drag an audio file here",
                    r.withTrimmedBottom (r.getHeight() * 0.15f), Justification::centred);
        g.setFont (Font (FontOptions (13.0f)));
        g.drawText ("WAV, AIFF, FLAC, MP3 ... or click LOAD SAMPLE",
                    r.withTrimmedTop (r.getHeight() * 0.32f), Justification::centred);
        return;
    }

    const auto area = r.reduced (10.0f, 12.0f);
    const float midY = area.getCentreY();
    const float halfH = area.getHeight() * 0.5f;
    const int n = (int) overview.peaks.size();

    const double len = jmax (1e-6, overview.lengthSeconds);
    const float startFrac = processor.pStart->get() / 100.0f;
    const bool stutter = processor.pStutter->get();
    const float sliceFrac = (float) (processor.getSliceSeconds() / len);
    const float x0 = area.getX() + startFrac * area.getWidth();
    const float x1 = jmin (area.getRight(), x0 + sliceFrac * area.getWidth());

    // loop region
    if (stutter)
    {
        g.setColour (Colours_::accent.withAlpha (0.16f));
        g.fillRect (Rectangle<float>::leftTopRightBottom (x0, area.getY(), jmax (x0 + 1.5f, x1), area.getBottom()));
    }

    // centre line
    g.setColour (Colours_::dim.withAlpha (0.25f));
    g.drawHorizontalLine ((int) midY, area.getX(), area.getRight());

    // peaks
    float maxPeak = 0.0f;
    for (auto p : overview.peaks) maxPeak = jmax (maxPeak, p);
    const float norm = maxPeak > 0.0f ? 0.95f / maxPeak : 1.0f;
    const float binW = area.getWidth() / (float) n;

    for (int i = 0; i < n; ++i)
    {
        const float x = area.getX() + i * binW;
        const float h = jmax (0.75f, overview.peaks[(size_t) i] * norm * halfH);
        const bool inLoop = stutter ? (x + binW >= x0 && x <= x1) : (x >= x0);
        g.setColour (inLoop ? (stutter ? Colours_::accent : Colours_::accent2) : Colours_::accent2.withAlpha (0.35f));
        g.fillRect (x, midY - h, jmax (1.0f, binW - 0.3f), h * 2.0f);
    }

    // start marker
    g.setColour (Colours_::text);
    g.fillRect (x0 - 1.0f, area.getY() - 4.0f, 2.0f, area.getHeight() + 8.0f);
    Path handle;
    handle.addTriangle (x0 - 6.0f, r.getY() + 2.0f, x0 + 6.0f, r.getY() + 2.0f, x0, r.getY() + 11.0f);
    g.fillPath (handle);

    // info text
    g.setFont (Font (FontOptions (12.0f)));
    g.setColour (Colours_::dim);
    g.drawText (String (overview.lengthSeconds, 2) + " s   " + String (overview.fileSampleRate / 1000.0, 1) + " kHz",
                r.reduced (12.0f, 6.0f), Justification::bottomRight);
    g.drawText ("click or drag to set start", r.reduced (12.0f, 6.0f), Justification::bottomLeft);

    if (dragOver)
    {
        g.setColour (Colours_::accent2);
        g.drawRoundedRectangle (r.reduced (1.0f), 10.0f, 2.0f);
    }
}

void WaveformView::setStartFromX (float x)
{
    const auto area = getLocalBounds().toFloat().reduced (10.0f, 12.0f);
    const float frac = jlimit (0.0f, 1.0f, (x - area.getX()) / area.getWidth());
    processor.pStart->setValueNotifyingHost (processor.pStart->convertTo0to1 (frac * 100.0f));
}

void WaveformView::mouseDown (const MouseEvent& e)
{
    if (! overview.hasSample) return;
    draggingStart = true;
    processor.pStart->beginChangeGesture();
    setStartFromX ((float) e.position.x);
}

void WaveformView::mouseDrag (const MouseEvent& e)
{
    if (draggingStart) setStartFromX ((float) e.position.x);
}

void WaveformView::mouseUp (const MouseEvent&)
{
    if (draggingStart) processor.pStart->endChangeGesture();
    draggingStart = false;
}

bool WaveformView::isInterestedInFileDrag (const StringArray& files)
{
    for (auto& f : files)
        if (processor.isSupportedAudioFile (f))
            return true;
    return false;
}

void WaveformView::filesDropped (const StringArray& files, int, int)
{
    dragOver = false;
    for (auto& f : files)
    {
        if (processor.isSupportedAudioFile (f))
        {
            const auto err = processor.loadSampleFile (File (f));
            if (onStatus) onStatus (err);
            break;
        }
    }
    repaint();
}

//==============================================================================
StutterSamplerEditor::StutterSamplerEditor (StutterSamplerProcessor& p)
    : AudioProcessorEditor (&p), processor (p), waveform (p)
{
    setLookAndFeel (&lnf);

    addAndMakeVisible (waveform);
    waveform.onStatus = [this] (const String& err) { if (err.isNotEmpty()) setStatus (err, true); else setStatus ({}); };

    loadButton.setColour (TextButton::buttonOnColourId, Colours_::accent2);
    loadButton.onClick = [this] { openFileChooser(); };
    addAndMakeVisible (loadButton);

    for (auto* b : { &stutterButton, &syncButton })
    {
        b->setClickingTogglesState (true);
        addAndMakeVisible (*b);
    }
    stutterButton.setColour (TextButton::buttonOnColourId, Colours_::accent);
    syncButton.setColour (TextButton::buttonOnColourId, Colours_::accent2);
    stutterAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (processor.apvts, ParamIDs::stutter, stutterButton);
    syncAtt    = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (processor.apvts, ParamIDs::sync, syncButton);
    stutterButton.setTooltip ("On: loops a slice of the sample. Off: plays the sample once.");
    syncButton.setTooltip ("On: Rate follows Cubase's tempo. Off: Rate is in milliseconds.");

    setupKnob (startKnob,    ParamIDs::start,    "START",   Colours_::text);
    setupKnob (divisionKnob, ParamIDs::division, "RATE",    Colours_::accent);
    setupKnob (timeKnob,     ParamIDs::time,     "RATE",    Colours_::accent);
    setupKnob (fadeKnob,     ParamIDs::fade,     "FADE",    Colours_::accent);
    setupKnob (attackKnob,   ParamIDs::attack,   "ATTACK",  Colours_::accent2);
    setupKnob (releaseKnob,  ParamIDs::release,  "RELEASE", Colours_::accent2);
    setupKnob (rootKnob,     ParamIDs::root,     "ROOT",    Colours_::text);
    setupKnob (gainKnob,     ParamIDs::gain,     "GAIN",    Colours_::text);

    sampleNameLabel.setFont (Font (FontOptions (14.0f)));
    sampleNameLabel.setColour (Label::textColourId, Colours_::dim);
    sampleNameLabel.setJustificationType (Justification::centredRight);
    addAndMakeVisible (sampleNameLabel);

    statusLabel.setFont (Font (FontOptions (12.5f)));
    statusLabel.setJustificationType (Justification::centredLeft);
    addAndMakeVisible (statusLabel);

    setSize (820, 470);
    timerCallback();
    startTimerHz (30);
}

StutterSamplerEditor::~StutterSamplerEditor()
{
    setLookAndFeel (nullptr);
}

void StutterSamplerEditor::setupKnob (Knob& k, const String& paramID, const String& name, Colour colour)
{
    k.slider.setColour (Slider::rotarySliderFillColourId, colour);
    k.slider.setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
    k.slider.setColour (Slider::textBoxBackgroundColourId, Colours::transparentBlack);
    k.slider.setColour (Slider::textBoxTextColourId, Colours_::text);
    k.slider.setTextBoxStyle (Slider::TextBoxBelow, false, 84, 20);
    k.slider.setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
    k.attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (processor.apvts, paramID, k.slider);
    k.label.setText (name, dontSendNotification);
    k.label.setFont (Font (FontOptions (12.0f, Font::bold)));
    k.label.setColour (Label::textColourId, Colours_::dim);
    k.label.setJustificationType (Justification::centred);
    addAndMakeVisible (k.slider);
    addAndMakeVisible (k.label);
}

void StutterSamplerEditor::openFileChooser()
{
    chooser = std::make_unique<FileChooser> ("Choose a sample", File(), processor.getSupportedWildcards());
    chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles,
                          [this] (const FileChooser& fc)
                          {
                              const auto f = fc.getResult();
                              if (f == File()) return;
                              const auto err = processor.loadSampleFile (f);
                              setStatus (err, err.isNotEmpty());
                          });
}

void StutterSamplerEditor::setStatus (const String& s, bool isError)
{
    errorShownAt = isError ? jmax ((uint32) 1, Time::getMillisecondCounter()) : 0;
    statusLabel.setColour (Label::textColourId, isError ? Colour (0xffff5c5c) : Colours_::dim);
    statusLabel.setText (s, dontSendNotification);
}

void StutterSamplerEditor::timerCallback()
{
    const bool sync = processor.pSync->get();
    divisionKnob.slider.setVisible (sync);
    timeKnob.slider.setVisible (! sync);
    divisionKnob.label.setVisible (sync);
    timeKnob.label.setVisible (! sync);

    const bool stutter = processor.pStutter->get();
    for (auto* k : { &divisionKnob, &timeKnob, &fadeKnob })
        k->slider.setEnabled (stutter);
    syncButton.setEnabled (stutter);

    const auto ov = processor.getOverview();
    sampleNameLabel.setText (ov.hasSample ? ov.name : "No sample loaded", dontSendNotification);

    const bool showingError = errorShownAt != 0 && Time::getMillisecondCounter() - errorShownAt < 6000;
    if (! showingError)
    {
        if (stutter)
        {
            const double ms = processor.getSliceSeconds() * 1000.0;
            String info = "Loop length " + String (ms, ms < 100 ? 1 : 0) + " ms";
            if (sync)
                info += "  (" + String (kDivisions[processor.pDivision->getIndex()].name) + " at "
                        + String (processor.getHostBpm(), 1) + " BPM)";
            statusLabel.setColour (Label::textColourId, Colours_::dim);
            statusLabel.setText (info, dontSendNotification);
        }
        else
        {
            statusLabel.setColour (Label::textColourId, Colours_::dim);
            statusLabel.setText ("Stutter off: notes play the sample once from Start", dontSendNotification);
        }
    }

    waveform.refreshOverlay();
}

void StutterSamplerEditor::paint (Graphics& g)
{
    g.fillAll (Colours_::bg);

    auto header = getLocalBounds().removeFromTop (56).reduced (20, 0);
    g.setColour (Colours_::text);
    g.setFont (Font (FontOptions (22.0f, Font::bold)));
    const Font titleFont (FontOptions (22.0f, Font::bold));
    g.setFont (titleFont);
    g.drawText ("STUTTERING", header, Justification::centredLeft);
    const int w1 = GlyphArrangement::getStringWidthInt (titleFont, "STUTTERING ");
    g.setColour (Colours_::accent);
    g.drawText ("STANLEY", header.withTrimmedLeft (w1), Justification::centredLeft);
    const int w2 = GlyphArrangement::getStringWidthInt (titleFont, "STUTTERING STANLEY ");
    g.setColour (Colours_::dim);
    g.setFont (Font (FontOptions (13.0f)));
    g.drawText ("v" + String (JucePlugin_VersionString).upToLastOccurrenceOf (".", false, false),
                header.withTrimmedLeft (w2 + 2).withTrimmedTop (6), Justification::centredLeft);

    // controls panel
    auto panel = getLocalBounds().withTrimmedTop (300).reduced (16, 0).withTrimmedBottom (14).toFloat();
    g.setColour (Colours_::panel);
    g.fillRoundedRectangle (panel, 10.0f);

    // group separators
    g.setColour (Colours_::bg);
    for (auto* k : { &startKnob, &attackKnob, &rootKnob })
    {
        const float x = (float) k->slider.getX() - 4.0f;
        g.fillRect (x, panel.getY() + 14.0f, 2.0f, panel.getHeight() - 28.0f);
    }
}

void StutterSamplerEditor::resized()
{
    auto b = getLocalBounds();
    auto header = b.removeFromTop (56).reduced (20, 12);
    loadButton.setBounds (header.removeFromRight (130));
    header.removeFromRight (12);
    sampleNameLabel.setBounds (header.withTrimmedLeft (330));

    b.removeFromTop (2);
    waveform.setBounds (b.removeFromTop (210).reduced (16, 0));
    statusLabel.setBounds (b.removeFromTop (32).reduced (22, 4));

    auto panel = b.reduced (16, 0).withTrimmedBottom (14).reduced (14, 12);

    auto toggles = panel.removeFromLeft (110);
    toggles = toggles.withSizeKeepingCentre (110, 84);
    stutterButton.setBounds (toggles.removeFromTop (38));
    toggles.removeFromTop (8);
    syncButton.setBounds (toggles.removeFromTop (38));
    panel.removeFromLeft (14);

    const int knobW = panel.getWidth() / 7;
    auto place = [&] (Knob& k)
    {
        auto col = panel.removeFromLeft (knobW);
        k.label.setBounds (col.removeFromTop (18));
        k.slider.setBounds (col.reduced (4, 0));
    };

    place (startKnob);
    place (divisionKnob);
    timeKnob.label.setBounds (divisionKnob.label.getBounds());
    timeKnob.slider.setBounds (divisionKnob.slider.getBounds());
    place (fadeKnob);
    place (attackKnob);
    place (releaseKnob);
    place (rootKnob);
    place (gainKnob);
}
