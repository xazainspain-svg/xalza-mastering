#include "PluginEditor.h"

using namespace juce;

namespace xazaui
{
LookAndFeel::LookAndFeel()
{
    setColour (Slider::textBoxTextColourId, text);
    setColour (Slider::textBoxOutlineColourId, panelEdge);
    setColour (Slider::textBoxBackgroundColourId, background);
    setColour (Slider::textBoxHighlightColourId, greenDim);
    setColour (TextEditor::backgroundColourId, background);
    setColour (TextEditor::outlineColourId, panelEdge);
    setColour (TextEditor::focusedOutlineColourId, green);
    setColour (Label::textColourId, dim);
    setColour (ComboBox::backgroundColourId, panel);
    setColour (ComboBox::textColourId, text);
    setColour (ComboBox::outlineColourId, panelEdge);
    setColour (ComboBox::arrowColourId, green);
    setColour (PopupMenu::backgroundColourId, panel);
    setColour (PopupMenu::textColourId, text);
    setColour (PopupMenu::highlightedBackgroundColourId, greenDim);
    setColour (ToggleButton::textColourId, text);
}

void LookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float start, float end, Slider&)
{
    const auto bounds = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (6.0f);
    const float r = jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto c = bounds.getCentre();
    const float angle = start + pos * (end - start);
    Path track; track.addCentredArc (c.x, c.y, r - 3, r - 3, 0, start, end, true);
    g.setColour (panelEdge); g.strokePath (track, PathStrokeType (4.0f, PathStrokeType::curved, PathStrokeType::rounded));
    Path value; value.addCentredArc (c.x, c.y, r - 3, r - 3, 0, start, angle, true);
    g.setColour (green); g.strokePath (value, PathStrokeType (4.0f, PathStrokeType::curved, PathStrokeType::rounded));
    g.setColour (panel.brighter (0.08f)); g.fillEllipse (Rectangle<float> (r * 1.3f, r * 1.3f).withCentre (c));
    g.setColour (panelEdge); g.drawEllipse (Rectangle<float> (r * 1.3f, r * 1.3f).withCentre (c), 1.0f);
    const Point<float> tip = c.getPointOnCircumference (r * 0.6f, angle), base = c.getPointOnCircumference (r * 0.25f, angle);
    g.setColour (text); g.drawLine ({ base, tip }, 2.0f);
}

void LookAndFeel::drawToggleButton (Graphics& g, ToggleButton& b, bool highlighted, bool)
{
    auto r = b.getLocalBounds().toFloat().reduced (2.0f);
    const bool on = b.getToggleState();
    g.setColour (on ? greenDim : panel); g.fillRoundedRectangle (r, 3.0f);
    g.setColour (on ? green : (highlighted ? dim : panelEdge)); g.drawRoundedRectangle (r, 3.0f, 1.0f);
    g.setColour (on ? text : dim);
    g.setFont (FontOptions (12.0f, Font::bold));
    g.drawText (b.getButtonText(), r, Justification::centred);
}

void LookAndFeel::drawComboBox (Graphics& g, int w, int h, bool, int, int, int, int, ComboBox&)
{
    auto r = Rectangle<float> (0, 0, (float) w, (float) h).reduced (1.0f);
    g.setColour (panel); g.fillRoundedRectangle (r, 3.0f);
    g.setColour (panelEdge); g.drawRoundedRectangle (r, 3.0f, 1.0f);
    Path arrow; const float ax = (float) w - 12.0f, ay = (float) h * 0.5f;
    arrow.addTriangle (ax - 4, ay - 2, ax + 4, ay - 2, ax, ay + 3);
    g.setColour (green); g.fillPath (arrow);
}
} // namespace xazaui

PrecisionClipEditor::PrecisionClipEditor (PrecisionClipProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);
    setupKnob (input, "input", "INPUT");
    setupKnob (ceiling, "ceiling", "CEILING");
    setupKnob (knee, "knee", "KNEE");
    setupKnob (asym, "asym", "ASYMMETRY");
    setupKnob (output, "output", "OUTPUT");
    setupKnob (mix, "mix", "MIX");
    setupToggle (adaa, "adaa", "ADAA");
    setupToggle (delta, "delta", "DELTA");
    setupToggle (match, "match", "GAIN MATCH");
    setupToggle (guard, "guard", "TP GUARD");
    setupChoice (curve, "curve");
    setupChoice (os, "os");
    setupChoice (stereo, "stereo");
    int id = 1;
    for (const auto& fp : PrecisionClipProcessor::factoryPresets()) presets.addItem (fp.name, id++);
    presets.setTextWhenNothingSelected ("Factory presets");
    presets.onChange = [this] { proc.applyFactoryPreset (presets.getSelectedId() - 1); };
    content.addAndMakeVisible (presets);

    setResizable (true, true);
    setResizeLimits (designW * 6 / 10, designH * 6 / 10, designW * 2, designH * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) designW / designH);
    setSize (designW, designH);
    startTimerHz (30);
}

PrecisionClipEditor::~PrecisionClipEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void PrecisionClipEditor::setupKnob (Knob& k, const char* id, const char* name)
{
    k.slider.setTextBoxStyle (Slider::TextBoxBelow, false, 86, 18);
    k.label.setText (name, dontSendNotification);
    k.label.setJustificationType (Justification::centred);
    k.label.setFont (FontOptions (11.0f, Font::bold));
    content.addAndMakeVisible (k.slider);
    content.addAndMakeVisible (k.label);
    k.attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.state, id, k.slider);
}

void PrecisionClipEditor::setupToggle (Toggle& t, const char* id, const char* name)
{
    t.button.setButtonText (name);
    content.addAndMakeVisible (t.button);
    t.attachment = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.state, id, t.button);
}

void PrecisionClipEditor::setupChoice (Choice& c, const char* id)
{
    if (auto* p = dynamic_cast<AudioParameterChoice*> (proc.state.getParameter (id)))
        c.box.addItemList (p->choices, 1);
    content.addAndMakeVisible (c.box);
    c.attachment = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (proc.state, id, c.box);
}

void PrecisionClipEditor::resized()
{
    content.setBounds (0, 0, designW, designH);
    content.setTransform (AffineTransform::scale ((float) getWidth() / designW, (float) getHeight() / designH));

    auto header = Rectangle<int> (0, 0, designW, 56).reduced (16, 12);
    presets.setBounds (header.removeFromRight (190));
    header.removeFromRight (10);
    stereo.box.setBounds (header.removeFromRight (70));
    header.removeFromRight (8);
    os.box.setBounds (header.removeFromRight (70));
    header.removeFromRight (8);
    curve.box.setBounds (header.removeFromRight (100));

    auto body = Rectangle<int> (0, 56, designW, designH - 56).reduced (16, 10);
    auto left = body.removeFromLeft (200);
    auto right = body.removeFromRight (230);
    auto placeKnob = [] (Knob& k, Rectangle<int> r) { k.label.setBounds (r.removeFromTop (16)); k.slider.setBounds (r); };
    const int kh = left.getHeight() / 2;
    auto row1 = left.removeFromTop (kh), row2 = left;
    placeKnob (input, row1.removeFromLeft (100)); placeKnob (ceiling, row1);
    placeKnob (knee, row2.removeFromLeft (100)); placeKnob (asym, row2);

    auto rk = right.removeFromTop (kh);
    placeKnob (output, rk.removeFromLeft (115)); placeKnob (mix, rk);
    auto toggles = right.removeFromTop (64).reduced (4, 2);
    const int tw = toggles.getWidth() / 2, th = toggles.getHeight() / 2;
    adaa.button.setBounds (toggles.getX(), toggles.getY(), tw - 2, th - 2);
    guard.button.setBounds (toggles.getX() + tw, toggles.getY(), tw - 2, th - 2);
    delta.button.setBounds (toggles.getX(), toggles.getY() + th, tw - 2, th - 2);
    match.button.setBounds (toggles.getX() + tw, toggles.getY() + th, tw - 2, th - 2);
    meterArea = right.reduced (4, 6);

    body.reduce (12, 0);
    curveArea = body.removeFromTop (body.getHeight() * 2 / 3);
    body.removeFromTop (8);
    historyArea = body;
}

void PrecisionClipEditor::timerCallback()
{
    auto& m = proc.meters();
    auto fall = [] (float current, float v) { return v >= current ? v : jmax (v, current - 1.5f); };
    inPeak = fall (inPeak, m.inputPeakDb.load());
    outTp = fall (outTp, m.outputTruePeakDb.load());
    depth = m.clipDepthDb.load();
    clipPct = m.clippedPercent.load();
    guardDb = m.guardDb.load();
    const int w = proc.historyWrite.load (std::memory_order_acquire);
    for (int i = 0; i < PrecisionClipProcessor::historySize; ++i)
        hist[(size_t) i] = proc.history[(size_t) ((w + i) % PrecisionClipProcessor::historySize)].load (std::memory_order_relaxed);
    repaint();
}

void PrecisionClipEditor::paint (Graphics& g)
{
    using namespace xazaui;
    g.fillAll (background);
    g.addTransform (content.getTransform());

    g.setColour (text); g.setFont (FontOptions (19.0f, Font::bold));
    g.drawText ("XAZA PRECISION CLIP", 16, 8, 300, 24, Justification::centredLeft);
    g.setColour (green); g.setFont (FontOptions (10.0f));
    g.drawText ("XAZAINSPAIN AUDIO TECHNOLOGIES", 16, 30, 300, 14, Justification::centredLeft);
    g.setColour (panelEdge); g.drawHorizontalLine (56, 0.0f, (float) designW);

    // transfer curve (input dBFS -> output, linear amplitude axes from -1.2 T .. +1.2 T)
    auto ca = curveArea.toFloat();
    g.setColour (panel); g.fillRoundedRectangle (ca, 4.0f);
    g.setColour (panelEdge); g.drawRoundedRectangle (ca, 4.0f, 1.0f);
    const auto inner = ca.reduced (12.0f);
    const double range = 1.6;
    auto toX = [&] (double v) { return inner.getX() + (float) ((v / range + 1.0) * 0.5) * inner.getWidth(); };
    auto toY = [&] (double v) { return inner.getBottom() - (float) ((v / range + 1.0) * 0.5) * inner.getHeight(); };
    g.setColour (panelEdge);
    g.drawLine (toX (0), inner.getY(), toX (0), inner.getBottom(), 1.0f);
    g.drawLine (inner.getX(), toY (0), inner.getRight(), toY (0), 1.0f);
    const double T = std::pow (10.0, proc.state.getRawParameterValue ("ceiling")->load() / 20.0);
    g.setColour (warn.withAlpha (0.6f));
    for (double s : { -T, T }) g.drawLine (inner.getX(), toY (s), inner.getRight(), toY (s), 1.0f);
    g.setColour (dim.withAlpha (0.4f)); g.drawLine (toX (-range), toY (-range), toX (range), toY (range), 1.0f);
    Path curvePath;
    for (int i = 0; i <= 300; ++i)
    {
        const double x = -range + 2.0 * range * i / 300.0;
        const auto pt = Point<float> (toX (x), toY (proc.transferCurve (x)));
        if (i == 0) curvePath.startNewSubPath (pt); else curvePath.lineTo (pt);
    }
    g.setColour (green); g.strokePath (curvePath, PathStrokeType (2.2f));
    const double inLin = std::pow (10.0, inPeak / 20.0);
    if (inPeak > -60.0)
    {
        const auto dot = Point<float> (toX (jmin (inLin, range)), toY (proc.transferCurve (jmin (inLin, range))));
        g.setColour (text); g.fillEllipse (Rectangle<float> (8, 8).withCentre (dot));
    }
    g.setColour (dim); g.setFont (FontOptions (11.0f));
    g.drawText ("TRANSFER", ca.reduced (8).toNearestInt(), Justification::topLeft);
    g.drawText ("ceiling " + String (Decibels::gainToDecibels (T), 1) + " dB", ca.reduced (8).toNearestInt(), Justification::topRight);

    // clip-depth history: bars downward from the top = dB removed by the clipper
    auto ha = historyArea.toFloat();
    g.setColour (panel); g.fillRoundedRectangle (ha, 4.0f);
    g.setColour (panelEdge); g.drawRoundedRectangle (ha, 4.0f, 1.0f);
    const auto hi = ha.reduced (6.0f, 6.0f);
    const float bw = hi.getWidth() / (float) hist.size();
    for (size_t i = 0; i < hist.size(); ++i)
    {
        const float d = jlimit (0.0f, 12.0f, -hist[i]) / 12.0f;
        if (d <= 0.0f) continue;
        g.setColour (d > 0.5f ? warn : green);
        g.fillRect (hi.getX() + bw * (float) i, hi.getY(), jmax (1.0f, bw - 0.5f), d * hi.getHeight());
    }
    g.setColour (dim); g.drawText ("CLIP DEPTH (0..12 dB)", ha.reduced (8).toNearestInt(), Justification::bottomLeft);

    // meters
    auto ma = meterArea.toFloat();
    g.setColour (panel); g.fillRoundedRectangle (ma, 4.0f);
    g.setColour (panelEdge); g.drawRoundedRectangle (ma, 4.0f, 1.0f);
    auto row = [&] (int i, const String& name, float value, const String& unit, float norm, Colour c)
    {
        auto r = ma.reduced (10.0f, 6.0f).withHeight (22.0f).translated (0, 23.0f * (float) i);
        g.setColour (dim); g.setFont (FontOptions (11.0f));
        g.drawText (name, r.withWidth (82.0f), Justification::centredLeft);
        g.setColour (text);
        g.drawText (value <= -119.0f ? String ("-inf") : String (value, 1) + unit, r.removeFromRight (64.0f), Justification::centredRight);
        auto bar = r.withTrimmedLeft (84.0f).reduced (2.0f, 7.0f);
        g.setColour (background); g.fillRect (bar);
        g.setColour (c); g.fillRect (bar.withWidth (bar.getWidth() * jlimit (0.0f, 1.0f, norm)));
    };
    row (0, "IN PEAK", inPeak, " dB", (inPeak + 48.0f) / 54.0f, green);
    row (1, "OUT TP", outTp, " dB", (outTp + 48.0f) / 48.0f, outTp > -0.1f ? warn : green);
    row (2, "CLIP", depth, " dB", -depth / 12.0f, warn);
    row (3, "CLIPPED", clipPct, " %", clipPct / 25.0f, warn);
    row (4, "TP GUARD", guardDb, " dB", -guardDb / 6.0f, warn);
}
