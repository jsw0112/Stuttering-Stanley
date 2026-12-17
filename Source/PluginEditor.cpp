#include "PluginEditor.h"
#include "BinaryData.h"

using namespace juce;

//==============================================================================
// Look and feel
//==============================================================================
StanleyLookAndFeel::StanleyLookAndFeel()
{
    setColour (Slider::textBoxTextColourId, Colours_::ink);
    setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
    setColour (Slider::textBoxBackgroundColourId, Colours::transparentBlack);
    setColour (Label::textColourId, Colours_::ink);
    setColour (TextButton::textColourOffId, Colours_::ink);
    setColour (TextButton::textColourOnId, Colours_::ink);
    setColour (ResizableWindow::backgroundColourId, Colours_::cream);
    setColour (TooltipWindow::textColourId, Colours_::ink);
}

Font StanleyLookAndFeel::cartoonFont (float height)
{
    static Typeface::Ptr chewy = Typeface::createSystemTypefaceFor (BinaryData::ChewyRegular_ttf,
                                                                   BinaryData::ChewyRegular_ttfSize);
    return Font (FontOptions (chewy).withHeight (height));
}

void StanleyLookAndFeel::drawSticker (Graphics& g, Rectangle<float> r, float corner, Colour fill,
                                      float shadow, float outline)
{
    auto body = r.withTrimmedRight (shadow).withTrimmedBottom (shadow).reduced (outline * 0.5f);
    if (shadow > 0.0f)
    {
        g.setColour (Colours_::ink);
        g.fillRoundedRectangle (body.translated (shadow, shadow), corner);
    }
    g.setColour (fill);
    g.fillRoundedRectangle (body, corner);
    g.setColour (Colours_::ink);
    g.drawRoundedRectangle (body, corner, outline);
}

void StanleyLookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos,
                                           float startAngle, float endAngle, Slider& s)
{
    const auto bounds = Rectangle<int> (x, y, w, h).toFloat();
    const float r = jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f - 4.0f;
    const auto c = bounds.getCentre();
    const float angle = startAngle + pos * (endAngle - startAngle);
    auto colour = s.findColour (Slider::rotarySliderFillColourId);
    if (! s.isEnabled())
        colour = colour.withSaturation (0.1f).withBrightness (0.85f);

    // arc track + value
    const float arcR = r - 3.0f;
    Path track, value;
    track.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, startAngle, endAngle, true);
    value.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, startAngle, angle, true);
    g.setColour (Colours_::ink.withAlpha (0.12f));
    g.strokePath (track, PathStrokeType (6.0f, PathStrokeType::curved, PathStrokeType::rounded));
    g.setColour (colour);
    g.strokePath (value, PathStrokeType (6.0f, PathStrokeType::curved, PathStrokeType::rounded));

    // body with offset shadow
    const float br = r * 0.70f;
    g.setColour (Colours_::ink);
    g.fillEllipse (Rectangle<float> (br * 2, br * 2).withCentre (c.translated (3.0f, 3.5f)));
    g.setColour (colour);
    g.fillEllipse (Rectangle<float> (br * 2, br * 2).withCentre (c));
    g.setColour (Colours::white.withAlpha (0.35f));
    g.fillEllipse (Rectangle<float> (br * 0.8f, br * 0.55f).withCentre (c.translated (-br * 0.3f, -br * 0.42f)));
    g.setColour (Colours_::ink);
    g.drawEllipse (Rectangle<float> (br * 2, br * 2).withCentre (c), 2.5f);

    // pointer dot
    const float pr = br * 0.62f;
    const Point<float> dot (c.x + pr * std::sin (angle), c.y - pr * std::cos (angle));
    g.setColour (Colours_::paper);
    g.fillEllipse (Rectangle<float> (11.0f, 11.0f).withCentre (dot));
    g.setColour (Colours_::ink);
    g.drawEllipse (Rectangle<float> (11.0f, 11.0f).withCentre (dot), 2.0f);
}

void StanleyLookAndFeel::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat();
    const bool on = b.getToggleState() || ! b.getClickingTogglesState();
    auto fill = on ? b.findColour (TextButton::buttonOnColourId) : Colours_::paper;
    if (over) fill = fill.brighter (0.06f);
    if (! b.isEnabled()) fill = fill.withSaturation (0.15f);
    const float shadow = down ? 1.5f : 4.0f;
    if (down) r = r.translated (2.5f, 2.5f).withTrimmedRight (2.5f).withTrimmedBottom (2.5f);
    drawSticker (g, r, r.getHeight() * 0.45f, fill, shadow);
}

void StanleyLookAndFeel::drawButtonText (Graphics& g, TextButton& b, bool, bool down)
{
    auto r = b.getLocalBounds().withTrimmedRight (4).withTrimmedBottom (4);
    if (down) r = r.translated (2, 2);
    g.setFont (cartoonFont (21.0f));
    auto c = Colours_::ink;
    if (b.getClickingTogglesState() && ! b.getToggleState()) c = Colours_::inkSoft;
    g.setColour (b.isEnabled() ? c : c.withAlpha (0.4f));
    String text = b.getButtonText();
    if (b.getClickingTogglesState())
        text << (b.getToggleState() ? "  on" : "  off");
    g.drawText (text, r, Justification::centred);
}

Label* StanleyLookAndFeel::createSliderTextBox (Slider& s)
{
    auto* l = LookAndFeel_V4::createSliderTextBox (s);
    l->setFont (Font (FontOptions (13.5f, Font::bold)));
    l->setColour (Label::textColourId, Colours_::ink);
    l->setColour (Label::backgroundColourId, Colours::transparentBlack);
    l->setColour (Label::outlineColourId, Colours::transparentBlack);
    l->setColour (Label::outlineWhenEditingColourId, Colours_::ink);
    return l;
}

void StanleyLookAndFeel::drawTooltip (Graphics& g, const String& text, int width, int height)
{
    g.fillAll (Colours_::paper);
    g.setColour (Colours_::ink);
    g.drawRect (0, 0, width, height, 2);
    g.setFont (Font (FontOptions (13.5f)));
    g.drawFittedText (text, Rectangle<int> (width, height).reduced (8, 4), Justification::centredLeft, 3);
}

//==============================================================================
// Stanley the skipping record
//==============================================================================
StanleyMascot::StanleyMascot (StutterSamplerProcessor& p) : processor (p)
{
    lastCount = processor.getRetriggerCount();
    setInterceptsMouseClicks (false, false);
    startTimerHz (40);
}

void StanleyMascot::timerCallback()
{
    const int count = processor.getRetriggerCount();
    const bool hit = count != lastCount;
    lastCount = count;

    if (hit)
    {
        bounce = 1.0f;
        lookTarget = { rng.nextFloat() * 2.0f - 1.0f, rng.nextFloat() * 1.6f - 0.8f };
    }
    busy = jlimit (0.0f, 1.0f, busy * 0.94f + (hit ? 0.25f : 0.0f));
    bounce *= 0.78f;
    spin += 0.015f + busy * 0.22f;
    bob += 0.05f;

    if (! hit && rng.nextInt (90) == 0)
        lookTarget = { rng.nextFloat() * 1.6f - 0.8f, rng.nextFloat() * 1.0f - 0.5f };
    look += (lookTarget - look) * 0.25f;

    if (blinkFrames > 0) --blinkFrames;
    if (--framesToBlink <= 0)
    {
        blinkFrames = 5;
        framesToBlink = 80 + rng.nextInt (160);
    }
    repaint();
}

void StanleyMascot::paint (Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    const float R = jmin (b.getWidth(), b.getHeight()) * 0.5f - 7.0f;
    const float hop = bounce * 7.0f + std::sin (bob) * 1.2f;
    const Point<float> c (b.getCentreX(), b.getCentreY() - hop - 2.0f);
    const float sx = 1.0f + bounce * 0.07f, sy = 1.0f - bounce * 0.07f;

    // ground shadow
    g.setColour (Colours_::ink.withAlpha (0.18f));
    const float shW = R * (1.5f - bounce * 0.3f);
    g.fillEllipse (Rectangle<float> (shW, R * 0.22f).withCentre ({ b.getCentreX(), b.getBottom() - 5.0f }));

    Graphics::ScopedSaveState save (g);
    g.addTransform (AffineTransform::scale (sx, sy, c.x, c.y));

    // record
    const auto disc = Rectangle<float> (R * 2, R * 2).withCentre (c);
    g.setColour (Colour (0xff231b36));
    g.fillEllipse (disc);
    g.setColour (Colours::white.withAlpha (0.10f));
    for (float k : { 0.86f, 0.74f, 0.62f })
        g.drawEllipse (Rectangle<float> (R * 2 * k, R * 2 * k).withCentre (c), 1.2f);

    // rotating shine
    g.setColour (Colours::white.withAlpha (0.28f));
    for (float a : { spin, spin + MathConstants<float>::pi })
    {
        Path shine;
        shine.addCentredArc (c.x, c.y, R * 0.8f, R * 0.8f, 0.0f, a, a + 0.6f, true);
        g.strokePath (shine, PathStrokeType (3.0f, PathStrokeType::curved, PathStrokeType::rounded));
    }

    // centre label
    const float lr = R * 0.34f;
    const Point<float> lc (c.x, c.y + R * 0.18f);
    g.setColour (Colours_::tomato);
    g.fillEllipse (Rectangle<float> (lr * 2, lr * 2).withCentre (lc));
    g.setColour (Colours_::sun);
    g.fillEllipse (Rectangle<float> (lr * 0.5f, lr * 0.5f).withCentre (lc.translated (lr * 0.6f * std::cos (spin), lr * 0.6f * std::sin (spin))));
    g.setColour (Colours_::cream);
    g.fillEllipse (Rectangle<float> (R * 0.11f, R * 0.11f).withCentre (lc));

    g.setColour (Colours_::ink);
    g.drawEllipse (disc, 2.5f);

    // cheeks
    g.setColour (Colours_::pink.withAlpha (0.85f));
    for (float side : { -1.0f, 1.0f })
        g.fillEllipse (Rectangle<float> (R * 0.24f, R * 0.14f).withCentre ({ c.x + side * R * 0.6f, c.y + R * 0.08f }));

    // googly eyes
    const float ex = R * 0.25f, ey = R * 0.29f * (blinkFrames > 0 ? 0.15f : 1.0f);
    for (float side : { -1.0f, 1.0f })
    {
        const Point<float> e (c.x + side * R * 0.31f, c.y - R * 0.33f);
        const auto eye = Rectangle<float> (ex * 2, ey * 2).withCentre (e);
        g.setColour (Colours::white);
        g.fillEllipse (eye);
        g.setColour (Colours_::ink);
        g.drawEllipse (eye, 2.2f);
        if (blinkFrames == 0)
        {
            const Point<float> pp (e.x + look.x * ex * 0.45f, e.y + look.y * ey * 0.4f);
            g.fillEllipse (Rectangle<float> (ex * 0.9f, ex * 0.9f).withCentre (pp));
            g.setColour (Colours::white);
            g.fillEllipse (Rectangle<float> (ex * 0.28f, ex * 0.28f).withCentre (pp.translated (-ex * 0.18f, -ex * 0.2f)));
        }
    }

    // mouth: a smile when calm, a wobbly line while stuttering
    Path mouth;
    const float mw = R * 0.36f, my = c.y + R * 0.55f;
    if (busy > 0.35f)
    {
        mouth.startNewSubPath (c.x - mw, my);
        for (int i = 1; i <= 6; ++i)
            mouth.lineTo (c.x - mw + i * (mw * 2 / 6), my + ((i % 2) ? -R * 0.06f : R * 0.06f));
    }
    else
    {
        mouth.startNewSubPath (c.x - mw, my - R * 0.04f);
        mouth.quadraticTo (c.x, my + R * 0.14f, c.x + mw, my - R * 0.04f);
    }
    g.setColour (Colours_::cream);
    g.strokePath (mouth, PathStrokeType (2.6f, PathStrokeType::curved, PathStrokeType::rounded));

    // "skip" marks
    if (bounce > 0.08f)
    {
        g.setColour (Colours_::ink.withAlpha (jmin (1.0f, bounce * 1.6f)));
        for (int i = 0; i < 3; ++i)
        {
            const float a = -0.9f + i * 0.45f;
            const Point<float> p0 (c.x + std::cos (a) * R * 1.08f, c.y + std::sin (a) * R * 1.08f);
            const Point<float> p1 (c.x + std::cos (a) * R * 1.28f, c.y + std::sin (a) * R * 1.28f);
            g.drawLine ({ p0, p1 }, 2.5f);
        }
    }
}

//==============================================================================
// Waveform / drop zone
//==============================================================================
WaveformView::WaveformView (StutterSamplerProcessor& p) : processor (p)
{
    processor.addChangeListener (this);
    overview = processor.getOverview();
    setMouseCursor (MouseCursor::PointingHandCursor);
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

Rectangle<float> WaveformView::waveArea() const
{
    return getLocalBounds().toFloat().withTrimmedRight (4).withTrimmedBottom (4).reduced (18.0f, 22.0f);
}

void WaveformView::paint (Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    StanleyLookAndFeel::drawSticker (g, r, 16.0f, dragOver ? Colours_::teal.withAlpha (0.18f).overlaidWith (Colours_::paper.withAlpha (0.6f))
                                                            : Colours_::paper);
    const auto inner = r.withTrimmedRight (4).withTrimmedBottom (4);

    if (! overview.hasSample)
    {
        Path border, dashed;
        border.addRoundedRectangle (inner.reduced (12.0f), 12.0f);
        const float dashes[] = { 9.0f, 7.0f };
        PathStrokeType (2.5f, PathStrokeType::curved, PathStrokeType::rounded).createDashedStroke (dashed, border, dashes, 2);
        g.setColour (dragOver ? Colours_::teal : Colours_::inkSoft.withAlpha (0.6f));
        g.fillPath (dashed);

        g.setColour (Colours_::ink);
        g.setFont (StanleyLookAndFeel::cartoonFont (34.0f));
        g.drawText (dragOver ? "Let go! Stanley's hungry" : "Drop a sound on Stanley!",
                    inner.withTrimmedBottom (inner.getHeight() * 0.18f), Justification::centred);
        g.setColour (Colours_::inkSoft);
        g.setFont (Font (FontOptions (14.0f)));
        g.drawText ("WAV, AIFF, FLAC, MP3 ... or click Load sample",
                    inner.withTrimmedTop (inner.getHeight() * 0.38f), Justification::centred);
        return;
    }

    const auto area = waveArea();
    const float midY = area.getCentreY();
    const float halfH = area.getHeight() * 0.5f;
    const double len = jmax (1e-6, overview.lengthSeconds);
    const float startFrac = processor.pStart->get() / 100.0f;
    const bool stutter = processor.pStutter->get();
    const float sliceFrac = (float) (processor.getSliceSeconds() / len);
    const float x0 = area.getX() + startFrac * area.getWidth();
    const float x1 = jmin (area.getRight(), x0 + sliceFrac * area.getWidth());

    // loop region
    if (stutter)
    {
        g.setColour (Colours_::sun.withAlpha (0.35f));
        g.fillRoundedRectangle (Rectangle<float>::leftTopRightBottom (x0, area.getY() - 6.0f, jmax (x0 + 4.0f, x1),
                                                                     area.getBottom() + 6.0f), 6.0f);
    }

    // chunky rounded bars
    const int nPeaks = (int) overview.peaks.size();
    const float pitch = 5.0f, barW = 3.2f;
    const int nBars = jmax (1, (int) (area.getWidth() / pitch));
    float maxPeak = 0.0f;
    for (auto p : overview.peaks) maxPeak = jmax (maxPeak, p);
    const float norm = maxPeak > 0.0f ? 0.95f / maxPeak : 1.0f;

    for (int i = 0; i < nBars; ++i)
    {
        const int p0 = i * nPeaks / nBars, p1 = jmax (p0 + 1, (i + 1) * nPeaks / nBars);
        float m = 0.0f;
        for (int k = p0; k < jmin (p1, nPeaks); ++k) m = jmax (m, overview.peaks[(size_t) k]);
        const float x = area.getX() + i * pitch;
        const float h = jmax (1.6f, m * norm * halfH);
        const bool inLoop = stutter ? (x + barW >= x0 && x <= x1) : (x >= x0);
        g.setColour (inLoop ? (stutter ? Colours_::tomato : Colours_::teal) : Colours_::teal.withAlpha (0.35f));
        g.fillRoundedRectangle (x, midY - h, barW, h * 2.0f, barW * 0.5f);
    }

    // start marker with a grab handle
    g.setColour (Colours_::ink);
    g.fillRoundedRectangle (x0 - 1.5f, area.getY() - 8.0f, 3.0f, area.getHeight() + 16.0f, 1.5f);
    const auto knob = Rectangle<float> (16.0f, 16.0f).withCentre ({ x0, area.getY() - 9.0f });
    g.setColour (Colours_::tomato);
    g.fillEllipse (knob);
    g.setColour (Colours_::ink);
    g.drawEllipse (knob, 2.2f);

    g.setFont (StanleyLookAndFeel::cartoonFont (16.0f));
    g.setColour (Colours_::inkSoft);
    const auto textArea = inner.reduced (16.0f, 4.0f);
    g.drawText (String (overview.lengthSeconds, 2) + " sec  /  " + String (overview.fileSampleRate / 1000.0, 1) + " kHz",
                textArea, Justification::bottomRight);
    g.drawText ("click or drag to move the start", textArea, Justification::bottomLeft);
}

void WaveformView::setStartFromX (float x)
{
    const auto area = waveArea();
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
// Editor
//==============================================================================
StutterSamplerEditor::StutterSamplerEditor (StutterSamplerProcessor& p)
    : AudioProcessorEditor (&p), processor (p), mascot (p), waveform (p)
{
    setLookAndFeel (&lnf);
    tooltips.setLookAndFeel (&lnf);

    addAndMakeVisible (mascot);
    addAndMakeVisible (waveform);
    waveform.onStatus = [this] (const String& err) { if (err.isNotEmpty()) setStatus (err, true); else setStatus ({}); };

    loadButton.setColour (TextButton::buttonOnColourId, Colours_::sun);
    loadButton.onClick = [this] { openFileChooser(); };
    addAndMakeVisible (loadButton);

    for (auto* b : { &stutterButton, &syncButton })
    {
        b->setClickingTogglesState (true);
        addAndMakeVisible (*b);
    }
    stutterButton.setColour (TextButton::buttonOnColourId, Colours_::tomato);
    syncButton.setColour (TextButton::buttonOnColourId, Colours_::teal);
    stutterAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (processor.apvts, ParamIDs::stutter, stutterButton);
    syncAtt    = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (processor.apvts, ParamIDs::sync, syncButton);
    stutterButton.setTooltip ("On: holding a key loops a slice of the sample. Off: plays the sample once.");
    syncButton.setTooltip ("On: Rate is a note value that follows Cubase's tempo. Off: Rate is in milliseconds.");

    setupKnob (startKnob,    ParamIDs::start,    "Start",   Colours_::grape,  MidiCC::start);
    setupKnob (divisionKnob, ParamIDs::division, "Rate",    Colours_::tomato, MidiCC::rate);
    setupKnob (timeKnob,     ParamIDs::time,     "Rate",    Colours_::tomato, MidiCC::rate);
    setupKnob (fadeKnob,     ParamIDs::fade,     "Fade",    Colours_::pink,   MidiCC::fade);
    setupKnob (attackKnob,   ParamIDs::attack,   "Attack",  Colours_::teal,   MidiCC::attack);
    setupKnob (releaseKnob,  ParamIDs::release,  "Release", Colours_::teal,   MidiCC::release);
    setupKnob (rootKnob,     ParamIDs::root,     "Root",    Colours_::sun,    -1);
    setupKnob (gainKnob,     ParamIDs::gain,     "Gain",    Colours_::grape,  MidiCC::gain);

    startKnob.slider.setTooltip ("Where in the sample the loop starts. MIDI CC 4");
    divisionKnob.slider.setTooltip ("Loop length as a note value (follows tempo). MIDI CC 1");
    timeKnob.slider.setTooltip ("Loop length in milliseconds. MIDI CC 1");
    fadeKnob.slider.setTooltip ("0% = hard choppy repeats, 100% = soft gated repeats. MIDI CC 15");
    attackKnob.slider.setTooltip ("Fade-in when a key is pressed. MIDI CC 21");
    releaseKnob.slider.setTooltip ("Fade-out after a key is let go. MIDI CC 2");
    rootKnob.slider.setTooltip ("The key that plays the sample at its original pitch.");
    gainKnob.slider.setTooltip ("Output level. MIDI CC 11");

    sampleNameLabel.setFont (StanleyLookAndFeel::cartoonFont (18.0f));
    sampleNameLabel.setColour (Label::textColourId, Colours_::inkSoft);
    sampleNameLabel.setJustificationType (Justification::centredRight);
    addAndMakeVisible (sampleNameLabel);

    statusLabel.setFont (StanleyLookAndFeel::cartoonFont (17.0f));
    statusLabel.setJustificationType (Justification::centredLeft);
    addAndMakeVisible (statusLabel);

    setSize (880, 560);
    timerCallback();
    startTimerHz (30);
}

StutterSamplerEditor::~StutterSamplerEditor()
{
    tooltips.setLookAndFeel (nullptr);
    setLookAndFeel (nullptr);
}

void StutterSamplerEditor::setupKnob (Knob& k, const String& paramID, const String& name, Colour colour, int cc)
{
    k.cc = cc;
    k.slider.setColour (Slider::rotarySliderFillColourId, colour);
    k.slider.setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
    k.slider.setColour (Slider::textBoxBackgroundColourId, Colours::transparentBlack);
    k.slider.setColour (Slider::textBoxTextColourId, Colours_::ink);
    k.slider.setTextBoxStyle (Slider::TextBoxBelow, false, 84, 20);
    k.slider.setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
    k.attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (processor.apvts, paramID, k.slider);
    k.label.setText (name, dontSendNotification);
    k.label.setFont (StanleyLookAndFeel::cartoonFont (21.0f));
    k.label.setColour (Label::textColourId, Colours_::ink);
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
    statusLabel.setColour (Label::textColourId, isError ? Colours_::tomato.darker (0.2f) : Colours_::inkSoft);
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
    sampleNameLabel.setText (ov.hasSample ? ov.name : "nothing loaded yet", dontSendNotification);

    const bool showingError = errorShownAt != 0 && Time::getMillisecondCounter() - errorShownAt < 6000;
    if (! showingError)
    {
        String info;
        if (stutter)
        {
            const double ms = processor.getSliceSeconds() * 1000.0;
            info = "Stanley repeats every " + String (ms, ms < 100 ? 1 : 0) + " ms";
            if (sync)
                info += "  (" + String (kDivisions[processor.pDivision->getIndex()].name) + " at "
                        + String (processor.getHostBpm(), 1) + " BPM)";
        }
        else
        {
            info = "Stutter's off: keys play the sample once from the start marker";
        }
        statusLabel.setColour (Label::textColourId, Colours_::inkSoft);
        statusLabel.setText (info, dontSendNotification);
    }

    waveform.refreshOverlay();
}

void StutterSamplerEditor::paint (Graphics& g)
{
    // cream background with polka dots
    g.fillAll (Colours_::cream);
    g.setColour (Colours_::dots);
    for (int y = 10, row = 0; y < getHeight(); y += 26, ++row)
        for (int x = (row % 2) * 13 + 6; x < getWidth(); x += 26)
            g.fillEllipse ((float) x, (float) y, 6.0f, 6.0f);

    // wobbly title: "S-s-stuttering Stanley"
    const String title1 = "S-s-stuttering ", title2 = "Stanley";
    const auto titleFont = StanleyLookAndFeel::cartoonFont (44.0f);
    g.setFont (titleFont);
    float x = 128.0f;
    const float baseY = 54.0f;
    const String all = title1 + title2;
    for (int i = 0; i < all.length(); ++i)
    {
        const String ch = all.substring (i, i + 1);
        const float w = GlyphArrangement::getStringWidth (titleFont, ch);
        const float rot = 0.07f * std::sin ((float) i * 2.3f);
        const float dy = 2.5f * std::sin ((float) i * 1.7f + 0.5f);
        const auto t = AffineTransform::rotation (rot, x + w * 0.5f, baseY).translated (0.0f, dy);
        const bool second = i >= title1.length();
        // offset "shadow" letter, then the letter
        g.setColour (Colours_::ink);
        if (second)
            g.drawSingleLineText (ch, (int) (x + 2.5f), (int) (baseY + 2.5f), Justification::left);
        g.setColour (second ? Colours_::tomato : Colours_::ink);
        {
            Graphics::ScopedSaveState s (g);
            g.addTransform (t);
            g.drawSingleLineText (ch, (int) x, (int) baseY, Justification::left);
        }
        x += w;
    }

    g.setFont (StanleyLookAndFeel::cartoonFont (17.0f));
    g.setColour (Colours_::inkSoft);
    g.drawText ("v" + String (JucePlugin_VersionString).upToLastOccurrenceOf (".", false, false)
                    + "  -  the sample stutterer", 130, 62, 300, 24, Justification::centredLeft);

    // controls card
    StanleyLookAndFeel::drawSticker (g, controlsCard.toFloat(), 16.0f, Colours_::paper);

    // CC badges under the knobs
    g.setFont (StanleyLookAndFeel::cartoonFont (14.0f));
    for (auto* k : { &startKnob, &divisionKnob, &timeKnob, &fadeKnob, &attackKnob, &releaseKnob, &gainKnob })
    {
        if (! k->slider.isVisible() || k->cc < 0)
            continue;
        const auto sb = k->slider.getBounds();
        const auto badge = Rectangle<float> (50.0f, 18.0f).withCentre ({ (float) sb.getCentreX(), (float) sb.getBottom() + 10.0f });
        g.setColour (Colours_::cream);
        g.fillRoundedRectangle (badge, 9.0f);
        g.setColour (Colours_::ink.withAlpha (0.55f));
        g.drawRoundedRectangle (badge, 9.0f, 1.3f);
        g.drawText ("CC " + String (k->cc), badge, Justification::centred);
    }
}

void StutterSamplerEditor::resized()
{
    auto b = getLocalBounds();

    auto header = b.removeFromTop (104);
    mascot.setBounds (header.getX() + 14, header.getY() + 6, 100, 98);
    auto headerRight = header.reduced (18, 0).withTrimmedTop (22).withHeight (48);
    loadButton.setBounds (headerRight.removeFromRight (160));
    headerRight.removeFromRight (14);
    sampleNameLabel.setBounds (headerRight.withTrimmedLeft (440));

    b.removeFromTop (6);
    waveform.setBounds (b.removeFromTop (206).reduced (16, 0));
    statusLabel.setBounds (b.removeFromTop (34).reduced (24, 4));

    controlsCard = b.reduced (16, 0).withTrimmedBottom (14);
    auto panel = controlsCard.withTrimmedRight (4).withTrimmedBottom (4).reduced (16, 14);

    auto toggles = panel.removeFromLeft (124).withSizeKeepingCentre (124, 104);
    stutterButton.setBounds (toggles.removeFromTop (48));
    toggles.removeFromTop (8);
    syncButton.setBounds (toggles.removeFromTop (48));
    panel.removeFromLeft (10);

    const int knobW = panel.getWidth() / 7;
    auto place = [&] (Knob& k)
    {
        auto col = panel.removeFromLeft (knobW);
        k.label.setBounds (col.removeFromTop (26));
        col.removeFromBottom (20); // room for the CC badge
        k.slider.setBounds (col.reduced (2, 0));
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
