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

void ToneDisplay::paint (Graphics& g)
{
    using namespace xazaui;
    auto r = getLocalBounds().toFloat();
    g.setColour (background); g.fillRect (r);
    r = r.reduced (4, 6).withTrimmedBottom (12);
    auto xf = [&] (double f) { return r.getX() + (float) (std::log (f / 20.0) / std::log (1000.0)) * r.getWidth(); };
    auto yd = [&] (double db) { return jmap ((float) jlimit (-12.0, 12.0, db), -12.0f, 12.0f, r.getBottom(), r.getY()); };
    g.setFont (FontOptions (9.0f));
    for (double f : { 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0 })
    {
        g.setColour (panelEdge.withAlpha (0.6f)); g.drawVerticalLine ((int) xf (f), r.getY(), r.getBottom());
        g.setColour (dim); g.drawText (f >= 1000.0 ? String (roundToInt (f / 1000.0)) + "k" : String (roundToInt (f)), (int) xf (f) - 15, (int) r.getBottom() + 1, 30, 10, Justification::centred);
    }
    for (int db : { -12, -6, 0, 6, 12 })
    {
        g.setColour (db == 0 ? dim.withAlpha (0.6f) : panelEdge.withAlpha (0.6f)); g.drawHorizontalLine ((int) yd (db), r.getX(), r.getRight());
        g.setColour (dim); g.drawText ((db > 0 ? "+" : "") + String (db), (int) r.getRight() - 26, (int) yd (db) - 10, 24, 10, Justification::centredRight);
    }
    const auto p = proc.readParams();
    const double fs = proc.getSampleRate() > 0 ? proc.getSampleRate() : 48000.0;
    auto curve = [&] (const xaza::atone::Gains& gn)
    {
        const auto k = xaza::atone::designShape (p, gn, fs);
        Path path;
        for (int i = 0; i <= 200; ++i)
        {
            const double f = 20.0 * std::pow (1000.0, i / 200.0);
            const float x = xf (f), y = yd (xaza::atone::shapeDb (k, std::min (f, 0.49 * fs), fs));
            if (i == 0) path.startNewSubPath (x, y); else path.lineTo (x, y);
        }
        return path;
    };
    // full depth (k = 1) for reference
    const xaza::atone::Gains full { p.amount * p.bodyDb, p.amount * p.presenceDb, p.amount * p.airDb };
    Path fp = curve (full);
    Path dashed; const float dl[] = { 4.0f, 4.0f };
    PathStrokeType (1.0f).createDashedStroke (dashed, fp, dl, 2);
    g.setColour (dim); g.fillPath (dashed);
    const xaza::atone::Gains now { proc.engine.bodyNow.load(), proc.engine.presenceNow.load(), proc.engine.airNow.load() };
    Path np = curve (now);
    Path fill (np); fill.lineTo (r.getRight(), yd (0)); fill.lineTo (r.getX(), yd (0)); fill.closeSubPath();
    g.setColour (green.withAlpha (0.12f)); g.fillPath (fill);
    g.setColour (green); g.strokePath (np, PathStrokeType (2.0f));
    g.setColour (dim); g.setFont (FontOptions (10.0f));
    g.drawText ("green: applied now   dashed: full depth" + String (p.levelComp ? "   level comp " + String (proc.engine.compDb.load(), 1) + " dB" : ""),
                (int) r.getX() + 6, (int) r.getY() + 2, 420, 12, Justification::centredLeft);
}

void LevelMeter::paint (Graphics& g)
{
    using namespace xazaui;
    auto r = getLocalBounds().toFloat();
    g.setColour (background); g.fillRect (r);
    auto bar = r.removeFromLeft (34).reduced (6, 8);
    auto y = [&] (float db) { return jmap (jlimit (-60.0f, 0.0f, db), -60.0f, 0.0f, bar.getBottom(), bar.getY()); };
    g.setColour (panelEdge); g.fillRect (bar);
    const float lv = proc.engine.levelDb.load(), ref = proc.state.getRawParameterValue ("reference")->load();
    g.setColour (green); g.fillRect (bar.withTop (y (lv)));
    g.setColour (warn); g.fillRect (bar.getX() - 4, y (ref) - 1, bar.getWidth() + 8, 2.0f);
    g.setFont (FontOptions (9.0f)); g.setColour (dim);
    for (int db : { 0, -20, -40, -60 }) g.drawText (String (db), (int) bar.getRight() + 2, (int) y ((float) db) - 5, 24, 10, Justification::centredLeft);
    auto t = r.withTrimmedLeft (30).reduced (4, 8);
    auto line = [&] (const String& a, const String& b, Colour c)
    {
        auto row = t.removeFromTop (34);
        g.setColour (dim); g.setFont (FontOptions (10.0f)); g.drawText (a, row.removeFromTop (14), Justification::centredLeft);
        g.setColour (c); g.setFont (FontOptions (15.0f, Font::bold)); g.drawText (b, row, Justification::centredLeft);
    };
    line ("LEVEL (RMS)", lv <= -119.0f ? String ("-inf") : String (lv, 1) + " dBFS", text);
    line ("REFERENCE", String (ref, 1) + " dBFS", warn);
    line ("BELOW REF.", String (proc.engine.deficitDb.load(), 1) + " dB", text);
    line ("DEPTH", String (roundToInt (proc.engine.depth.load() * 100.0f)) + " %", green);
}

AdaptiveToneEditor::AdaptiveToneEditor (AdaptiveToneProcessor& p) : AudioProcessorEditor (p), proc (p), display (p), meter (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);
    content.addAndMakeVisible (display);
    content.addAndMakeVisible (meter);
    display.setTooltip ("Green: tone shaping applied now. Dashed: the curve at full depth (programme 20 dB below the reference with Adapt 100 %, or any level with Adapt 0).");
    meter.setTooltip ("Programme RMS level (green) against the reference (amber). The further below the reference, the deeper the shaping (Adapt).");

    preset.setTextWhenNothingSelected ("Presets");
    int id = 1; for (const auto& f : AdaptiveToneProcessor::factoryPresets()) preset.addItem (f.name, id++);
    preset.onChange = [this] { proc.applyFactoryPreset (preset.getSelectedId() - 1); };
    content.addAndMakeVisible (preset);

    const char* ids[] = { "body", "bodyfreq", "presence", "presfreq", "air", "airfreq", "amount", "adapt", "reference", "speed", "mix", "output" };
    const char* names[] = { "BODY", "FREQ", "PRESENCE", "FREQ", "AIR", "FREQ", "AMOUNT", "ADAPT", "REFERENCE", "SPEED", "MIX", "OUTPUT" };
    const char* tips[] = { "Low shelf gain (weight and warmth).", "Low shelf corner.",
                           "Bell gain in the presence region.", "Presence bell centre.",
                           "High shelf gain (openness).", "High shelf corner.",
                           "Overall depth of the shaping.",
                           "0 %: fixed EQ. 100 %: the shaping depends on level: none at or above the reference, full 20 dB below.",
                           "Programme RMS level where the adaptive shaping is zero.",
                           "How quickly the level detector follows the programme.",
                           "Parallel blend with the dry signal.", "Output gain." };
    for (size_t k = 0; k < knobs.size(); ++k)
    {
        auto& kn = knobs[k];
        kn.name = names[k];
        kn.s.setTextBoxStyle (Slider::TextBoxBelow, false, 74, 18);
        kn.s.setTooltip (tips[k]);
        kn.att = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.state, ids[k], kn.s);
        content.addAndMakeVisible (kn.s);
    }
    compAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.state, "levelcomp", levelComp);
    levelComp.setTooltip ("Keeps the level of pink noise unchanged (power-mean of the curve 20 Hz .. 20 kHz).");
    deltaAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.state, "delta", delta);
    delta.setTooltip ("Hear only what the shaping adds or removes.");
    for (auto* b : { &levelComp, &delta }) content.addAndMakeVisible (b);

    setResizable (true, true);
    setResizeLimits (designW * 6 / 10, designH * 6 / 10, designW * 2, designH * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) designW / designH);
    setSize (designW, designH);
    startTimerHz (30);
}

AdaptiveToneEditor::~AdaptiveToneEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void AdaptiveToneEditor::resized()
{
    content.setBounds (0, 0, designW, designH);
    content.setTransform (AffineTransform::scale ((float) getWidth() / designW, (float) getHeight() / designH));
    auto header = Rectangle<int> (0, 0, designW, 56).reduced (16, 14);
    preset.setBounds (header.removeFromRight (200));
    header.removeFromRight (10);
    delta.setBounds (header.removeFromRight (64)); header.removeFromRight (6);
    levelComp.setBounds (header.removeFromRight (104));

    auto body = Rectangle<int> (0, 56, designW, designH - 56).reduced (16, 12);
    auto controls = body.removeFromBottom (200);
    body.removeFromBottom (12);
    meterBox = body.removeFromRight (190); body.removeFromRight (12);
    dispBox = body;
    display.setBounds (dispBox.reduced (10).withTrimmedTop (18));
    meter.setBounds (meterBox.reduced (10).withTrimmedTop (18));

    toneBox = controls.removeFromLeft (440); controls.removeFromLeft (12);
    outBox = controls.removeFromRight (180); controls.removeFromRight (12);
    adaptBox = controls;
    auto row = [this] (Rectangle<int> box, std::initializer_list<int> ks)
    {
        auto r = box.reduced (10).withTrimmedTop (22);
        const int w = r.getWidth() / (int) ks.size();
        for (int k : ks) { auto c = r.removeFromLeft (w).reduced (3, 2); c.removeFromTop (16); knobs[(size_t) k].s.setBounds (c); }
    };
    row (toneBox, { 0, 1, 2, 3, 4, 5 });
    row (adaptBox, { 6, 7, 8, 9 });
    row (outBox, { 10, 11 });
}

void AdaptiveToneEditor::timerCallback()
{
    auto fall = [] (float c, float v) { return v >= c ? v : jmax (v, c - 1.5f); };
    inPk = fall (inPk, proc.engine.inputPeakDb.load());
    outPk = fall (outPk, proc.engine.outputPeakDb.load());
    display.repaint(); meter.repaint();
    repaint (0, 0, designW, 56);
}

void AdaptiveToneEditor::paint (Graphics& g)
{
    using namespace xazaui;
    g.fillAll (background);
    g.addTransform (content.getTransform());
    g.setColour (text); g.setFont (FontOptions (19.0f, Font::bold));
    g.drawText ("XAZA ADAPTIVE TONE", 16, 8, 320, 24, Justification::centredLeft);
    g.setColour (green); g.setFont (FontOptions (10.0f));
    g.drawText ("XAZAINSPAIN AUDIO TECHNOLOGIES", 16, 30, 300, 14, Justification::centredLeft);
    g.setColour (dim); g.setFont (FontOptions (11.0f));
    g.drawText ("level-adaptive tone shaping  |  latency 0", 300, 12, 300, 14, Justification::centredLeft);
    auto pk = [] (float v) { return v <= -119.0f ? String ("-inf") : String (v, 1); };
    g.drawText ("IN " + pk (inPk) + "   OUT " + pk (outPk) + " dBFS", 300, 28, 300, 14, Justification::centredLeft);
    g.setColour (panelEdge); g.drawHorizontalLine (56, 0.0f, (float) designW);

    auto box = [&] (Rectangle<int> a, const char* title)
    {
        g.setColour (panel); g.fillRoundedRectangle (a.toFloat(), 4.0f);
        g.setColour (panelEdge); g.drawRoundedRectangle (a.toFloat(), 4.0f, 1.0f);
        g.setColour (dim); g.setFont (FontOptions (12.0f, Font::bold));
        g.drawText (title, a.reduced (12, 6).removeFromTop (16), Justification::centredLeft);
    };
    box (dispBox, "TONE CURVE");
    box (meterBox, "LEVEL");
    box (toneBox, "TONE");
    box (adaptBox, "ADAPTIVE");
    box (outBox, "OUTPUT");
    for (size_t k = 0; k < knobs.size(); ++k)
    {
        const bool main = k == 0 || k == 2 || k == 4 || k == 6 || k == 7;
        g.setColour (main ? text : dim.brighter (0.4f)); g.setFont (FontOptions (main ? 12.5f : 11.0f, Font::bold));
        g.drawText (knobs[k].name, knobs[k].s.getBounds().withHeight (16).translated (0, -16).expanded (8, 0), Justification::centred);
    }
}
