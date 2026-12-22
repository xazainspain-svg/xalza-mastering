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

VocalLevelerEditor::VocalLevelerEditor (VocalLevelerProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);
    setupKnob (gate, "gate", "GATE", "Downward expander: below this RMS level the gain falls 3 dB per dB (max 40 dB). Fully left = off.");
    setupKnob (comp, "comp", "COMPRESSION", "One control: lowers the threshold (0 to -36 dBFS RMS) and raises the ratio (1:1 to 6:1).");
    setupKnob (ceiling, "ceiling", "CEILING", "Look-ahead peak ceiling (2 ms): the sample peak never exceeds this value.");
    setupKnob (output, "output", "OUTPUT", "Output gain before the ceiling.");
    setupKnob (schpf, "schpf", "SC HPF", "High-pass on the detector only: low rumble and plosives no longer drive the gate and compressor.");
    setupChoice (release, "release", "Compressor release: Fast 60 ms, Medium 150 ms, Slow 400 ms.");
    setupToggle (makeup, "makeup", "AUTO MAKEUP", "Adds back the gain reduction at -18 dBFS RMS, so a typical vocal keeps its level.");
    int id = 1;
    for (const auto& fp : VocalLevelerProcessor::factoryPresets()) presets.addItem (fp.name, id++);
    presets.setTextWhenNothingSelected ("Factory presets");
    presets.onChange = [this] { proc.applyFactoryPreset (presets.getSelectedId() - 1); };
    content.addAndMakeVisible (presets);

    setResizable (true, true);
    setResizeLimits (designW * 6 / 10, designH * 6 / 10, designW * 2, designH * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) designW / designH);
    setSize (designW, designH);
    startTimerHz (30);
}

VocalLevelerEditor::~VocalLevelerEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void VocalLevelerEditor::setupKnob (Knob& k, const char* id, const char* name, const char* tip)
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

void VocalLevelerEditor::setupToggle (Toggle& t, const char* id, const char* name, const char* tip)
{
    t.button.setButtonText (name);
    t.button.setTooltip (tip);
    content.addAndMakeVisible (t.button);
    t.attachment = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.state, id, t.button);
}

void VocalLevelerEditor::setupChoice (Choice& c, const char* id, const char* tip)
{
    if (auto* p = dynamic_cast<AudioParameterChoice*> (proc.state.getParameter (id)))
        c.box.addItemList (p->choices, 1);
    c.box.setTooltip (tip);
    content.addAndMakeVisible (c.box);
    c.attachment = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (proc.state, id, c.box);
}

void VocalLevelerEditor::resized()
{
    content.setBounds (0, 0, designW, designH);
    content.setTransform (AffineTransform::scale ((float) getWidth() / designW, (float) getHeight() / designH));

    auto header = Rectangle<int> (0, 0, designW, 56).reduced (16, 12);
    presets.setBounds (header.removeFromRight (210));
    header.removeFromRight (10);
    release.box.setBounds (header.removeFromRight (110));
    header.removeFromRight (10);
    makeup.button.setBounds (header.removeFromRight (120));

    auto body = Rectangle<int> (0, 56, designW, designH - 56).reduced (16, 10);
    auto left = body.removeFromLeft (360);
    curveArea = left.removeFromTop (300);
    left.removeFromTop (8);
    historyArea = left;
    body.removeFromLeft (14);

    auto placeKnob = [] (Knob& k, Rectangle<int> r) { k.label.setBounds (r.removeFromTop (16)); k.slider.setBounds (r); };
    Knob* grid[1][5] = { { &gate, &comp, &ceiling, &output, &schpf } };
    const int kw = body.getWidth() / 5, kh = 140;
    for (int r = 0; r < 1; ++r)
    {
        auto row = body.removeFromTop (kh);
        for (int c = 0; c < 5; ++c) { auto cell = row.removeFromLeft (kw).reduced (4, 2); if (grid[r][c] != nullptr) placeKnob (*grid[r][c], cell); }
    }
    body.removeFromTop (10);
    meterArea = body;
}

void VocalLevelerEditor::timerCallback()
{
    auto& m = proc.meters();
    auto fall = [] (float current, float v) { return v >= current ? v : jmax (v, current - 1.5f); };
    inPeak = fall (inPeak, m.inputPeakDb.load());
    outPk = fall (outPk, m.outputPeakDb.load());
    detDb = m.detectorDb.load();
    gateNow = m.gateDb.load();
    limNow = m.limiterDb.load();
    const float g = m.gainReductionDb.load();
    gr = g <= gr ? g : jmin (0.0f, gr + 0.75f);
    if (g < grHold || --grHoldFrames <= 0) { grHold = g; grHoldFrames = 60; }
    needle += (1.0f - std::exp (-1.0f / (30.0f * 0.3f))) * (g - needle);   // 300 ms integration at 30 frames/s
    const int w = proc.historyWrite.load (std::memory_order_acquire);
    for (int i = 0; i < VocalLevelerProcessor::historySize; ++i)
    {
        const auto& h = proc.history[(size_t) ((w + i) % VocalLevelerProcessor::historySize)];
        hist[(size_t) i] = { h.inDb.load (std::memory_order_relaxed), h.outDb.load (std::memory_order_relaxed), h.grDb.load (std::memory_order_relaxed) };
    }
    repaint();
}

void VocalLevelerEditor::paint (Graphics& g)
{
    using namespace xazaui;
    g.fillAll (background);
    g.addTransform (content.getTransform());

    g.setColour (text); g.setFont (FontOptions (19.0f, Font::bold));
    g.drawText ("XAZA VOCAL LEVELER", 16, 8, 340, 24, Justification::centredLeft);
    g.setColour (green); g.setFont (FontOptions (10.0f));
    g.drawText ("XAZAINSPAIN AUDIO TECHNOLOGIES", 16, 30, 300, 14, Justification::centredLeft);
    g.setColour (dim); g.setFont (FontOptions (11.0f));
    g.drawText ("gate, comp, ceiling", 250, 20, 110, 16, Justification::centredLeft);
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
    const float thr = (float) xaza::vlv::thresholdFor (proc.state.getRawParameterValue ("comp")->load());
    g.setColour (warn.withAlpha (0.5f)); g.drawVerticalLine ((int) toX (thr), in.getY(), in.getBottom());
    const float gth = proc.state.getRawParameterValue ("gate")->load();
    if (gth > -79.9f) { g.setColour (Colour (0xff5ab4e6).withAlpha (0.6f)); g.drawVerticalLine ((int) toX (gth), in.getY(), in.getBottom()); }
    const float ceil = proc.state.getRawParameterValue ("ceiling")->load();
    g.setColour (red.withAlpha (0.6f));
    for (float xx = in.getX(); xx < in.getRight(); xx += 8.0f) g.drawHorizontalLine ((int) toY (ceil), xx, jmin (xx + 4.0f, in.getRight()));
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
    g.drawText ("STATIC CURVE (RMS dB in -> dB out; dashed = peak ceiling)", ca.reduced (8).toNearestInt(), Justification::topLeft);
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
    // needle meter: gain reduction 0 .. -20 dB on a 100 degree arc, 300 ms integration; peak readouts on the side
    auto dial = ma.reduced (14.0f, 10.0f);
    auto side = dial.removeFromRight (150.0f);
    const auto c = Point<float> (dial.getCentreX(), dial.getBottom() - 8.0f);
    const float rad = jmin (dial.getWidth() * 0.5f, dial.getHeight() - 16.0f);
    const float a0 = -0.8727f, a1 = 0.8727f;   // -50 .. +50 degrees from vertical
    auto angleFor = [&] (float db) { return a1 - (a1 - a0) * jlimit (0.0f, 1.0f, -db / 20.0f); };
    Path arc; arc.addCentredArc (c.x, c.y, rad, rad, 0.0f, a0, a1, true);
    g.setColour (panelEdge); g.strokePath (arc, PathStrokeType (2.0f));
    g.setFont (FontOptions (10.0f));
    for (float db : { 0.0f, -2.0f, -4.0f, -6.0f, -10.0f, -14.0f, -20.0f })
    {
        const float an = angleFor (db);
        const auto p0 = c.getPointOnCircumference (rad - 6.0f, an), p1 = c.getPointOnCircumference (rad + 2.0f, an);
        g.setColour (dim); g.drawLine ({ p0, p1 }, 1.2f);
        const auto tp = c.getPointOnCircumference (rad + 12.0f, an);
        g.drawText (String ((int) db), Rectangle<float> (28.0f, 12.0f).withCentre (tp), Justification::centred);
    }
    const float an = angleFor (needle);
    g.setColour (red); g.drawLine ({ c, c.getPointOnCircumference (rad - 4.0f, an) }, 2.2f);
    g.setColour (text); g.fillEllipse (Rectangle<float> (8.0f, 8.0f).withCentre (c));
    g.setColour (dim); g.setFont (FontOptions (10.0f)); g.drawText ("GAIN REDUCTION (dB), 300 ms needle", dial.toNearestInt(), Justification::bottomLeft);
    auto line = [&] (const String& name, float value)
    {
        auto r = side.removeFromTop (30.0f);
        g.setColour (dim); g.setFont (FontOptions (10.0f, Font::bold)); g.drawText (name, r.removeFromTop (13.0f), Justification::centredLeft);
        g.setColour (text); g.setFont (FontOptions (16.0f, Font::bold));
        g.drawText (value <= -119.0f ? String ("-inf") : String (value, 1) + " dB", r, Justification::centredLeft);
    };
    line ("IN PEAK", inPeak);
    line ("OUT PEAK", outPk);
    line ("COMP GR", gr);
    line ("GATE", gateNow);
    line ("CEILING GR", limNow);
}
