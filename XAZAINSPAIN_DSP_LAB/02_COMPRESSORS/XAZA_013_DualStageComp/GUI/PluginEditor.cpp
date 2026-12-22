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

DualStageCompEditor::DualStageCompEditor (DualStageCompProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);
    setupKnob (s1Thr, "s1Threshold", "S1 THRESH", "Stage 1 (slow, RMS, 2:1, 12 dB knee): threshold. Recovery is quick after short peaks and slow after long loud passages.");
    setupKnob (s2Thr, "s2Threshold", "S2 THRESH", "Stage 2 (fast, peak, after stage 1): threshold.");
    setupKnob (s2Ratio, "s2Ratio", "S2 RATIO", "Stage 2 ratio: 1.2, 1.5, 2, 3, 4 or 6 to 1 (3 dB knee).");
    setupKnob (s2Att, "s2Attack", "S2 ATTACK", "Stage 2 attack time constant.");
    setupKnob (s2Rel, "s2Release", "S2 RELEASE", "Stage 2 release time constant.");
    setupKnob (output, "output", "OUTPUT", "Gain after both stages and the colour.");
    setupKnob (mix, "mix", "MIX", "Parallel compression against the dry signal delayed by the same latency.");
    setupToggle (s1On, "s1On", "STAGE 1", "Stage 1 on / off (20 ms fade).");
    setupToggle (s2On, "s2On", "STAGE 2", "Stage 2 on / off (20 ms fade).");
    setupChoice (colour, "colour", "Output colour: Clean, Warm (mostly even harmonics) or Iron (odd harmonics), 4x oversampled, DC removed.");
    setupChoice (stereo, "stereo", "Link: both channels follow the louder one. M/S: Mid and Side compressed separately.");
    int id = 1;
    for (const auto& fp : DualStageCompProcessor::factoryPresets()) presets.addItem (fp.name, id++);
    presets.setTextWhenNothingSelected ("Factory presets");
    presets.onChange = [this] { proc.applyFactoryPreset (presets.getSelectedId() - 1); };
    content.addAndMakeVisible (presets);

    setResizable (true, true);
    setResizeLimits (designW * 6 / 10, designH * 6 / 10, designW * 2, designH * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) designW / designH);
    setSize (designW, designH);
    startTimerHz (30);
}

DualStageCompEditor::~DualStageCompEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void DualStageCompEditor::setupKnob (Knob& k, const char* id, const char* name, const char* tip)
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

void DualStageCompEditor::setupToggle (Toggle& t, const char* id, const char* name, const char* tip)
{
    t.button.setButtonText (name);
    t.button.setTooltip (tip);
    content.addAndMakeVisible (t.button);
    t.attachment = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.state, id, t.button);
}

void DualStageCompEditor::setupChoice (Choice& c, const char* id, const char* tip)
{
    if (auto* p = dynamic_cast<AudioParameterChoice*> (proc.state.getParameter (id)))
        c.box.addItemList (p->choices, 1);
    c.box.setTooltip (tip);
    content.addAndMakeVisible (c.box);
    c.attachment = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (proc.state, id, c.box);
}

void DualStageCompEditor::resized()
{
    content.setBounds (0, 0, designW, designH);
    content.setTransform (AffineTransform::scale ((float) getWidth() / designW, (float) getHeight() / designH));

    auto header = Rectangle<int> (0, 0, designW, 56).reduced (16, 12);
    presets.setBounds (header.removeFromRight (210));
    header.removeFromRight (10);
    stereo.box.setBounds (header.removeFromRight (90));
    header.removeFromRight (8);
    colour.box.setBounds (header.removeFromRight (100));

    auto body = Rectangle<int> (0, 56, designW, designH - 56).reduced (16, 10);
    auto left = body.removeFromLeft (360);
    curveArea = left.removeFromTop (300);
    left.removeFromTop (8);
    historyArea = left;
    body.removeFromLeft (14);

    auto placeKnob = [] (Knob& k, Rectangle<int> r) { k.label.setBounds (r.removeFromTop (16)); k.slider.setBounds (r); };
    Knob* grid[2][4] = { { &s1Thr, &s2Thr, &s2Ratio, &s2Att }, { &s2Rel, &output, &mix, nullptr } };
    const int kw = body.getWidth() / 4, kh = 112;
    for (int r = 0; r < 2; ++r)
    {
        auto row = body.removeFromTop (kh);
        for (int c = 0; c < 4; ++c)
        {
            auto cell = row.removeFromLeft (kw).reduced (4, 2);
            if (grid[r][c] != nullptr) placeKnob (*grid[r][c], cell);
            else { cell.removeFromTop (18); s1On.button.setBounds (cell.removeFromTop (32).reduced (8, 2)); cell.removeFromTop (8); s2On.button.setBounds (cell.removeFromTop (32).reduced (8, 2)); }
        }
    }
    body.removeFromTop (10);
    meterArea = body;
}

void DualStageCompEditor::timerCallback()
{
    auto& m = proc.meters();
    auto fall = [] (float current, float v) { return v >= current ? v : jmax (v, current - 1.5f); };
    inPeak = fall (inPeak, m.inputPeakDb.load());
    outPk = fall (outPk, m.outputPeakDb.load());
    detDb = m.detectorDb.load();
    gr1 = m.stage1GrDb.load(); gr2 = m.stage2GrDb.load();
    const float g = m.gainReductionDb.load();
    gr = g <= gr ? g : jmin (0.0f, gr + 0.75f);
    if (g < grHold || --grHoldFrames <= 0) { grHold = g; grHoldFrames = 60; }
    needle += (1.0f - std::exp (-1.0f / (30.0f * 0.3f))) * (g - needle);   // 300 ms integration at 30 frames/s
    const int w = proc.historyWrite.load (std::memory_order_acquire);
    for (int i = 0; i < DualStageCompProcessor::historySize; ++i)
    {
        const auto& h = proc.history[(size_t) ((w + i) % DualStageCompProcessor::historySize)];
        hist[(size_t) i] = { h.inDb.load (std::memory_order_relaxed), h.outDb.load (std::memory_order_relaxed), h.grDb.load (std::memory_order_relaxed) };
    }
    repaint();
}

void DualStageCompEditor::paint (Graphics& g)
{
    using namespace xazaui;
    g.fillAll (background);
    g.addTransform (content.getTransform());

    g.setColour (text); g.setFont (FontOptions (19.0f, Font::bold));
    g.drawText ("XAZA DUAL STAGE COMP", 16, 8, 340, 24, Justification::centredLeft);
    g.setColour (green); g.setFont (FontOptions (10.0f));
    g.drawText ("XAZAINSPAIN AUDIO TECHNOLOGIES", 16, 30, 300, 14, Justification::centredLeft);
    g.setColour (dim); g.setFont (FontOptions (11.0f));
    g.drawText ("latency " + String (proc.latencySamples()) + " samples", 300, 20, 160, 16, Justification::centredLeft);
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
    const bool on1 = proc.state.getRawParameterValue ("s1On")->load() > 0.5f, on2 = proc.state.getRawParameterValue ("s2On")->load() > 0.5f;
    g.setColour (warn.withAlpha (0.5f));
    if (on1) g.drawVerticalLine ((int) toX (proc.state.getRawParameterValue ("s1Threshold")->load()), in.getY(), in.getBottom());
    if (on2) { g.setColour (red.withAlpha (0.5f)); g.drawVerticalLine ((int) toX (proc.state.getRawParameterValue ("s2Threshold")->load()), in.getY(), in.getBottom()); }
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
        const double xIn = jmin ((double) detDb, (double) hi);   // stage 1 RMS detector level
        const auto dot = Point<float> (toX (xIn), toY (proc.staticCurveDb (xIn)));
        g.setColour (text); g.fillEllipse (Rectangle<float> (8, 8).withCentre (dot));
    }
    g.setColour (dim); g.setFont (FontOptions (11.0f));
    g.drawText ("STATIC CURVE, BOTH STAGES (dB in -> dB out)", ca.reduced (8).toNearestInt(), Justification::topLeft);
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
        const float d = jlimit (0.0f, 30.0f, -hist[i].gr) / 30.0f;
        if (d <= 0.0f) continue;
        g.setColour (red.withAlpha (0.85f));
        g.fillRect (hiA.getX() + bw * (float) i, hiA.getY(), jmax (1.0f, bw), d * hiA.getHeight());
    }
    g.setColour (dim); g.drawText ("GAIN REDUCTION (0..30 dB)", ha.reduced (8, 4).toNearestInt(), Justification::bottomLeft);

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
        auto r = side.removeFromTop (34.0f);
        g.setColour (dim); g.setFont (FontOptions (10.0f, Font::bold)); g.drawText (name, r.removeFromTop (13.0f), Justification::centredLeft);
        g.setColour (text); g.setFont (FontOptions (16.0f, Font::bold));
        g.drawText (value <= -119.0f ? String ("-inf") : String (value, 1) + " dB", r, Justification::centredLeft);
    };
    line ("IN PEAK", inPeak);
    line ("OUT PEAK", outPk);
    line ("GR STAGE 1", gr1);
    line ("GR STAGE 2", gr2);
}
