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

TransparentCompEditor::TransparentCompEditor (TransparentCompProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);
    setupKnob (threshold, "threshold", "THRESHOLD", "Level where compression starts.");
    setupKnob (ratio, "ratio", "RATIO", "How much the level above the threshold is reduced (2:1 = half).");
    setupKnob (knee, "knee", "KNEE", "Width of the soft transition around the threshold. Wider = gentler.");
    setupKnob (attack, "attack", "ATTACK", "How fast the gain goes down. Slower lets transients through.");
    setupKnob (release, "release", "RELEASE", "How fast the gain comes back.");
    setupKnob (autorel, "autorel", "AUTO REL", "Program-dependent release: short peaks recover at the Release time, "
                                               "sustained compression recovers slower (less pumping on dense material).");
    setupKnob (detector, "detector", "RMS", "Detector: 0 % = peak (fast, precise), 100 % = RMS 10 ms (smoother, lower distortion).");
    setupKnob (schpf, "schpf", "SC HPF", "High-pass on the detector only: bass no longer drives the compression. The audio is not filtered.");
    setupKnob (link, "link", "LINK", "Stereo link in Stereo mode. In Mid/Side mode mid and side are compressed independently.");
    setupKnob (makeup, "makeup", "MAKEUP", "Gain after compression.");
    setupKnob (mix, "mix", "MIX", "Parallel compression: blend with the uncompressed signal (no latency, no phase shift).");
    setupKnob (output, "output", "OUTPUT", "Final output level.");
    setupToggle (automakeup, "automakeup", "AUTO MAKEUP", "Adds half of the static reduction of a full-scale level (static, no pumping).");
    setupToggle (delta, "delta", "DELTA", "Listen to what the compressor removes.");
    setupChoice (stereo, "stereo", "Stereo: one detector per channel, linked by LINK. Mid/Side: mid and side compressed independently.");
    int id = 1;
    for (const auto& fp : TransparentCompProcessor::factoryPresets()) presets.addItem (fp.name, id++);
    presets.setTextWhenNothingSelected ("Factory presets");
    presets.onChange = [this] { proc.applyFactoryPreset (presets.getSelectedId() - 1); };
    content.addAndMakeVisible (presets);

    setResizable (true, true);
    setResizeLimits (designW * 6 / 10, designH * 6 / 10, designW * 2, designH * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) designW / designH);
    setSize (designW, designH);
    startTimerHz (30);
}

TransparentCompEditor::~TransparentCompEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void TransparentCompEditor::setupKnob (Knob& k, const char* id, const char* name, const char* tip)
{
    k.slider.setTextBoxStyle (Slider::TextBoxBelow, false, 80, 18);
    k.slider.setTooltip (tip);
    k.label.setText (name, dontSendNotification);
    k.label.setJustificationType (Justification::centred);
    k.label.setFont (FontOptions (11.0f, Font::bold));
    content.addAndMakeVisible (k.slider);
    content.addAndMakeVisible (k.label);
    k.attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.state, id, k.slider);
}

void TransparentCompEditor::setupToggle (Toggle& t, const char* id, const char* name, const char* tip)
{
    t.button.setButtonText (name);
    t.button.setTooltip (tip);
    content.addAndMakeVisible (t.button);
    t.attachment = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.state, id, t.button);
}

void TransparentCompEditor::setupChoice (Choice& c, const char* id, const char* tip)
{
    if (auto* p = dynamic_cast<AudioParameterChoice*> (proc.state.getParameter (id)))
        c.box.addItemList (p->choices, 1);
    c.box.setTooltip (tip);
    content.addAndMakeVisible (c.box);
    c.attachment = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (proc.state, id, c.box);
}

void TransparentCompEditor::resized()
{
    content.setBounds (0, 0, designW, designH);
    content.setTransform (AffineTransform::scale ((float) getWidth() / designW, (float) getHeight() / designH));

    auto header = Rectangle<int> (0, 0, designW, 56).reduced (16, 12);
    presets.setBounds (header.removeFromRight (210));
    header.removeFromRight (10);
    stereo.box.setBounds (header.removeFromRight (100));

    auto body = Rectangle<int> (0, 56, designW, designH - 56).reduced (16, 10);
    auto left = body.removeFromLeft (360);
    curveArea = left.removeFromTop (300);
    left.removeFromTop (8);
    historyArea = left;
    body.removeFromLeft (14);

    auto placeKnob = [] (Knob& k, Rectangle<int> r) { k.label.setBounds (r.removeFromTop (16)); k.slider.setBounds (r); };
    Knob* grid[3][4] = { { &threshold, &ratio, &knee, &makeup }, { &attack, &release, &autorel, &detector }, { &schpf, &link, &mix, &output } };
    const int kw = body.getWidth() / 4, kh = 106;
    for (int r = 0; r < 3; ++r)
    {
        auto row = body.removeFromTop (kh);
        for (int c = 0; c < 4; ++c) placeKnob (*grid[r][c], row.removeFromLeft (kw).reduced (4, 2));
    }
    body.removeFromTop (4);
    auto toggles = body.removeFromTop (30);
    automakeup.button.setBounds (toggles.removeFromLeft (toggles.getWidth() / 2).reduced (4, 0));
    delta.button.setBounds (toggles.reduced (4, 0));
    body.removeFromTop (6);
    meterArea = body;
}

void TransparentCompEditor::timerCallback()
{
    auto& m = proc.meters();
    auto fall = [] (float current, float v) { return v >= current ? v : jmax (v, current - 1.5f); };
    inPeak = fall (inPeak, m.inputPeakDb.load());
    outPk = fall (outPk, m.outputPeakDb.load());
    detDb = m.detectorDb.load();
    const float g = m.gainReductionDb.load();
    gr = g <= gr ? g : jmin (0.0f, gr + 0.75f);
    if (g < grHold || --grHoldFrames <= 0) { grHold = g; grHoldFrames = 60; }
    const int w = proc.historyWrite.load (std::memory_order_acquire);
    for (int i = 0; i < TransparentCompProcessor::historySize; ++i)
    {
        const auto& h = proc.history[(size_t) ((w + i) % TransparentCompProcessor::historySize)];
        hist[(size_t) i] = { h.inDb.load (std::memory_order_relaxed), h.outDb.load (std::memory_order_relaxed), h.grDb.load (std::memory_order_relaxed) };
    }
    repaint();
}

void TransparentCompEditor::paint (Graphics& g)
{
    using namespace xazaui;
    g.fillAll (background);
    g.addTransform (content.getTransform());

    g.setColour (text); g.setFont (FontOptions (19.0f, Font::bold));
    g.drawText ("XAZA TRANSPARENT COMP", 16, 8, 340, 24, Justification::centredLeft);
    g.setColour (green); g.setFont (FontOptions (10.0f));
    g.drawText ("XAZAINSPAIN AUDIO TECHNOLOGIES", 16, 30, 300, 14, Justification::centredLeft);
    g.setColour (dim); g.setFont (FontOptions (11.0f));
    g.drawText ("zero latency", 360, 20, 200, 16, Justification::centredLeft);
    g.setColour (panelEdge); g.drawHorizontalLine (56, 0.0f, (float) designW);

    // static curve: input dB (x) -> output dB (y), -60 .. +6, with the live detector level
    auto ca = curveArea.toFloat();
    g.setColour (panel); g.fillRoundedRectangle (ca, 4.0f);
    g.setColour (panelEdge); g.drawRoundedRectangle (ca, 4.0f, 1.0f);
    const auto in = ca.reduced (28.0f, 14.0f).withTrimmedRight (-14.0f);
    const float lo = -60.0f, hi = 6.0f;
    auto toX = [&] (double db) { return jmap ((float) db, lo, hi, in.getX(), in.getRight()); };
    auto toY = [&] (double db) { return jmap (jlimit (lo, hi, (float) db), lo, hi, in.getBottom(), in.getY()); };
    g.setFont (FontOptions (10.0f));
    for (float db = -60.0f; db <= 0.0f; db += 12.0f)
    {
        g.setColour (panelEdge);
        g.drawVerticalLine ((int) toX (db), in.getY(), in.getBottom());
        g.drawHorizontalLine ((int) toY (db), in.getX(), in.getRight());
        g.setColour (dim.withAlpha (0.7f));
        g.drawText (String ((int) db), (int) in.getX() - 28, (int) toY (db) - 6, 24, 12, Justification::centredRight);
    }
    g.setColour (dim.withAlpha (0.4f)); g.drawLine (toX (lo), toY (lo), toX (hi), toY (hi), 1.0f);
    const float thr = proc.state.getRawParameterValue ("threshold")->load();
    g.setColour (warn.withAlpha (0.5f)); g.drawVerticalLine ((int) toX (thr), in.getY(), in.getBottom());
    Path curve;
    for (int i = 0; i <= 240; ++i)
    {
        const double x = lo + (hi - lo) * i / 240.0;
        const auto pt = Point<float> (toX (x), toY (proc.staticCurveDb (x)));
        if (i == 0) curve.startNewSubPath (pt); else curve.lineTo (pt);
    }
    g.setColour (green); g.strokePath (curve, PathStrokeType (2.2f));
    if (detDb > lo)
    {
        const auto dot = Point<float> (toX (jmin ((double) detDb, (double) hi)), toY (proc.staticCurveDb (jmin ((double) detDb, (double) hi))));
        g.setColour (text); g.fillEllipse (Rectangle<float> (8, 8).withCentre (dot));
    }
    g.setColour (dim); g.setFont (FontOptions (11.0f));
    g.drawText ("STATIC CURVE (dB in -> dB out)", ca.reduced (8).toNearestInt(), Justification::topLeft);
    g.setColour (text); g.setFont (FontOptions (20.0f, Font::bold));
    g.drawText (String (gr, 1) + " dB", ca.reduced (10, 22).toNearestInt(), Justification::topRight);
    g.setColour (dim); g.setFont (FontOptions (10.0f));
    g.drawText ("GR (max " + String (grHold, 1) + ")", ca.reduced (10, 46).toNearestInt(), Justification::topRight);

    // gain reduction history
    auto ha = historyArea.toFloat();
    g.setColour (panel); g.fillRoundedRectangle (ha, 4.0f);
    g.setColour (panelEdge); g.drawRoundedRectangle (ha, 4.0f, 1.0f);
    const auto hiA = ha.reduced (6.0f, 6.0f);
    const float bw = hiA.getWidth() / (float) hist.size();
    for (size_t i = 0; i < hist.size(); ++i)
    {
        const float d = jlimit (0.0f, 12.0f, -hist[i].gr) / 12.0f;
        if (d <= 0.0f) continue;
        g.setColour (red.withAlpha (0.85f));
        g.fillRect (hiA.getX() + bw * (float) i, hiA.getY(), jmax (1.0f, bw), d * hiA.getHeight());
    }
    g.setColour (dim); g.drawText ("GAIN REDUCTION (0..12 dB)", ha.reduced (8, 4).toNearestInt(), Justification::bottomLeft);

    // meters
    auto ma = meterArea.toFloat();
    g.setColour (panel); g.fillRoundedRectangle (ma, 4.0f);
    g.setColour (panelEdge); g.drawRoundedRectangle (ma, 4.0f, 1.0f);
    auto row = [&] (int i, const String& name, float value, const String& unit, float norm, Colour c)
    {
        auto r = ma.reduced (10.0f, 6.0f).withHeight (20.0f).translated (0, 21.0f * (float) i);
        g.setColour (dim); g.setFont (FontOptions (11.0f));
        g.drawText (name, r.withWidth (78.0f), Justification::centredLeft);
        g.setColour (text);
        g.drawText (value <= -119.0f ? String ("-inf") : String (value, 1) + unit, r.removeFromRight (66.0f), Justification::centredRight);
        auto bar = r.withTrimmedLeft (80.0f).reduced (2.0f, 6.0f);
        g.setColour (background); g.fillRect (bar);
        g.setColour (c); g.fillRect (bar.withWidth (bar.getWidth() * jlimit (0.0f, 1.0f, norm)));
    };
    row (0, "IN PEAK", inPeak, " dB", (inPeak + 60.0f) / 60.0f, green);
    row (1, "OUT PEAK", outPk, " dB", (outPk + 60.0f) / 60.0f, outPk > -0.1f ? warn : green);
    row (2, "GR", gr, " dB", -gr / 24.0f, red);
}
