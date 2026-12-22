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

void ImageDisplay::paint (Graphics& g)
{
    using namespace xazaui;
    auto all = getLocalBounds().toFloat();
    g.setColour (background); g.fillRect (all);
    // ---- vector scope (right) ----
    auto sq = all.removeFromRight (all.getHeight()).reduced (10);
    const auto c = sq.getCentre();
    const float rad = sq.getWidth() * 0.5f;
    g.setColour (panelEdge); g.drawEllipse (sq, 1.0f);
    g.drawLine (c.x, c.y - rad, c.x, c.y + rad, 0.8f);
    g.drawLine (c.x - rad * 0.707f, c.y - rad * 0.707f, c.x + rad * 0.707f, c.y + rad * 0.707f, 0.5f);
    g.drawLine (c.x + rad * 0.707f, c.y - rad * 0.707f, c.x - rad * 0.707f, c.y + rad * 0.707f, 0.5f);
    auto& sc = proc.engine.scope;
    const int w = sc.write.load (std::memory_order_acquire);
    float pk = 1.0e-4f;
    for (int i = 0; i < xaza::mbi::Scope::size; ++i) pk = jmax (pk, std::abs (sc.l[(size_t) i].load (std::memory_order_relaxed)), std::abs (sc.r[(size_t) i].load (std::memory_order_relaxed)));
    const float k = rad * 0.70710678f / pk;
    for (int i = 0; i < xaza::mbi::Scope::size; ++i)
    {
        const int idx = (w + i) & (xaza::mbi::Scope::size - 1);
        const float l = sc.l[(size_t) idx].load (std::memory_order_relaxed), rr = sc.r[(size_t) idx].load (std::memory_order_relaxed);
        g.setColour (green.withAlpha (0.15f + 0.6f * (float) i / xaza::mbi::Scope::size));
        g.fillRect (c.x + (l - rr) * 0.70710678f * k, c.y - (l + rr) * 0.70710678f * k, 1.6f, 1.6f);
    }
    g.setColour (dim); g.setFont (FontOptions (10.0f));
    g.drawText ("corr " + String (proc.engine.outCorrelation.load(), 2), (int) sq.getX(), (int) sq.getBottom() - 12, (int) sq.getWidth(), 12, Justification::centred);
    // ---- band strip (left) ----
    auto r = all.reduced (4, 4).withTrimmedBottom (12).withTrimmedRight (10);
    auto xf = [&] (double f) { return r.getX() + (float) (std::log (f / 20.0) / std::log (1000.0)) * r.getWidth(); };
    g.setFont (FontOptions (9.0f));
    for (double f : { 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0 })
    {
        g.setColour (panelEdge.withAlpha (0.5f)); g.drawVerticalLine ((int) xf (f), r.getY(), r.getBottom());
        g.setColour (dim); g.drawText (f >= 1000.0 ? String (roundToInt (f / 1000.0)) + "k" : String (roundToInt (f)), (int) xf (f) - 15, (int) r.getBottom() + 1, 30, 10, Justification::centred);
    }
    auto v = [this] (const String& id) { return (double) proc.state.getRawParameterValue (id)->load(); };
    const auto xo = proc.engine.ordered ({ v ("f1"), v ("f2"), v ("f3") });
    const double edges[] = { 20.0, xo[0], xo[1], xo[2], 20000.0 };
    const float top = r.getY() + 34.0f, bot = r.getBottom() - 4.0f;
    auto yw = [&] (double x) { return jmap ((float) jlimit (0.0, 2.0, x), 0.0f, 2.0f, bot, top); };
    g.setColour (dim.withAlpha (0.5f));
    for (float xx = r.getX(); xx < r.getRight(); xx += 8.0f) g.drawHorizontalLine ((int) yw (1.0), xx, xx + 4.0f);
    for (int b = 0; b < xaza::mbi::numBands; ++b)
    {
        const float x0 = xf (edges[b]), x1 = xf (edges[b + 1]);
        const double wd = v ("w" + String (b + 1)) * 0.01, wn = v ("a" + String (b + 1)) * 0.01;
        auto col = wd < 0.999 ? warn : (wd > 1.001 ? green : dim);
        g.setColour (col.withAlpha (0.22f)); g.fillRect (x0 + 2, yw (wd), x1 - x0 - 4, bot - yw (wd));
        g.setColour (col); g.drawHorizontalLine ((int) yw (wd), x0 + 2, x1 - 2);
        if (wn > 0.0)   // widening drawn on top of the width bar, as extra height
        {
            const float yt = yw (wd + wn), yb = yw (wd);
            g.setColour (green.withAlpha (0.35f));
            for (float yy = yt; yy < yb; yy += 4.0f) g.drawHorizontalLine ((int) yy, x0 + 2, x1 - 2);
        }
        if (b > 0) { g.setColour (text.withAlpha (0.7f)); g.drawVerticalLine ((int) x0, r.getY(), r.getBottom()); g.drawText (String (roundToInt (edges[b])) + " Hz", (int) x0 + 3, (int) bot - 12, 60, 10, Justification::centredLeft); }
        const float corr = proc.engine.correlation[(size_t) b].load();
        auto mr = Rectangle<float> (x0 + 6, r.getY() + 4, jmax (10.0f, x1 - x0 - 12), 8.0f);
        g.setColour (panelEdge); g.fillRect (mr);
        const float cx = mr.getX() + (corr + 1.0f) * 0.5f * mr.getWidth();
        g.setColour (corr < 0.0f ? red : green); g.fillRect (cx - 2.0f, mr.getY() - 2.0f, 4.0f, mr.getHeight() + 4.0f);
        g.setColour (dim); g.setFont (FontOptions (10.0f));
        if (x1 - x0 > 50) g.drawText ("corr " + String (corr, 2), (int) x0 + 4, (int) mr.getBottom() + 3, (int) (x1 - x0) - 8, 12, Justification::centredLeft);
        g.setColour (text); g.setFont (FontOptions (12.0f, Font::bold));
        g.drawText (String (roundToInt (wd * 100.0)) + " %" + (wn > 0.0 ? " +" + String (roundToInt (wn * 100.0)) : String()),
                    Rectangle<float> (x0, yw (wd + wn) - 18.0f, x1 - x0, 16.0f).toNearestInt(), Justification::centred);
    }
}

MultibandImagerEditor::MultibandImagerEditor (MultibandImagerProcessor& p) : AudioProcessorEditor (p), proc (p), display (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);
    content.addAndMakeVisible (display);
    display.setTooltip ("Per band: width of the existing side (bar; amber narrower, green wider), mono-compatible widening (hatched, on top) and measured correlation. Right: output vector scope.");

    preset.setTextWhenNothingSelected ("Presets");
    int id = 1; for (const auto& f : MultibandImagerProcessor::factoryPresets()) preset.addItem (f.name, id++);
    preset.onChange = [this] { proc.applyFactoryPreset (preset.getSelectedId() - 1); };
    content.addAndMakeVisible (preset);

    const char* ids[] = { "f1", "f2", "f3", "w1", "a1", "w2", "a2", "w3", "a3", "w4", "a4", "size", "output" };
    const char* names[] = { "XOVER 1", "XOVER 2", "XOVER 3", "WIDTH", "WIDEN", "WIDTH", "WIDEN", "WIDTH", "WIDEN", "WIDTH", "WIDEN", "SIZE", "OUTPUT" };
    for (size_t k = 0; k < knobs.size(); ++k)
    {
        auto& kn = knobs[k];
        kn.name = names[k];
        kn.s.setTextBoxStyle (Slider::TextBoxBelow, false, 62, 18);
        kn.s.setTooltip (k < 3 ? "Crossover (4th-order Linkwitz-Riley)."
                         : k == 11 ? "Size of the allpass network used for widening."
                         : k == 12 ? "Output gain."
                         : (k % 2 == 1 ? "Width of the side already in this band (0 % mono, 200 % double)."
                                       : "Mono-compatible widening in this band (decorrelated copy of the band's mid added as side)."));
        kn.att = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.state, ids[k], kn.s);
        content.addAndMakeVisible (kn.s);
    }

    setResizable (true, true);
    setResizeLimits (designW * 6 / 10, designH * 6 / 10, designW * 2, designH * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) designW / designH);
    setSize (designW, designH);
    startTimerHz (30);
}

MultibandImagerEditor::~MultibandImagerEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void MultibandImagerEditor::resized()
{
    content.setBounds (0, 0, designW, designH);
    content.setTransform (AffineTransform::scale ((float) getWidth() / designW, (float) getHeight() / designH));
    auto header = Rectangle<int> (0, 0, designW, 56).reduced (16, 14);
    preset.setBounds (header.removeFromRight (230));

    auto body = Rectangle<int> (0, 56, designW, designH - 56).reduced (16, 12);
    auto controls = body.removeFromBottom (210);
    body.removeFromBottom (12);
    dispBox = body;
    display.setBounds (dispBox.reduced (10).withTrimmedTop (18));
    xoBox = controls.removeFromLeft (230); controls.removeFromLeft (12);
    outBox = controls.removeFromRight (160); controls.removeFromRight (12);
    bandBox = controls;
    auto row = [this] (Rectangle<int> box, std::initializer_list<int> ks, int skipTop)
    {
        auto r = box.reduced (8).withTrimmedTop (skipTop);
        const int w = r.getWidth() / (int) ks.size();
        for (int k : ks) { auto c = r.removeFromLeft (w).reduced (2, 2); c.removeFromTop (16); knobs[(size_t) k].s.setBounds (c); }
    };
    row (xoBox, { 0, 1, 2 }, 40);
    row (bandBox, { 3, 4, 5, 6, 7, 8, 9, 10 }, 40);
    row (outBox, { 11, 12 }, 40);
}

void MultibandImagerEditor::timerCallback()
{
    auto fall = [] (float c, float v) { return v >= c ? v : jmax (v, c - 1.5f); };
    inPk = fall (inPk, proc.engine.inputPeakDb.load());
    outPk = fall (outPk, proc.engine.outputPeakDb.load());
    display.repaint();
    repaint (0, 0, designW, 56);
}

void MultibandImagerEditor::paint (Graphics& g)
{
    using namespace xazaui;
    g.fillAll (background);
    g.addTransform (content.getTransform());
    g.setColour (text); g.setFont (FontOptions (19.0f, Font::bold));
    g.drawText ("XAZA MULTIBAND IMAGER", 16, 8, 340, 24, Justification::centredLeft);
    g.setColour (green); g.setFont (FontOptions (10.0f));
    g.drawText ("XAZAINSPAIN AUDIO TECHNOLOGIES", 16, 30, 300, 14, Justification::centredLeft);
    g.setColour (dim); g.setFont (FontOptions (11.0f));
    g.drawText ("4-band width + mono-compatible widening  |  latency 0", 330, 12, 340, 14, Justification::centredLeft);
    auto pk = [] (float v) { return v <= -119.0f ? String ("-inf") : String (v, 1); };
    g.drawText ("IN " + pk (inPk) + "   OUT " + pk (outPk) + " dBFS", 330, 28, 300, 14, Justification::centredLeft);
    g.setColour (panelEdge); g.drawHorizontalLine (56, 0.0f, (float) designW);

    auto box = [&] (Rectangle<int> a, const char* title)
    {
        g.setColour (panel); g.fillRoundedRectangle (a.toFloat(), 4.0f);
        g.setColour (panelEdge); g.drawRoundedRectangle (a.toFloat(), 4.0f, 1.0f);
        g.setColour (dim); g.setFont (FontOptions (12.0f, Font::bold));
        g.drawText (title, a.reduced (12, 6).removeFromTop (16), Justification::centredLeft);
    };
    box (dispBox, "IMAGE PER BAND");
    box (xoBox, "CROSSOVERS");
    box (bandBox, "BANDS");
    box (outBox, "OUTPUT");
    // band titles over each pair of knobs
    const char* bn[] = { "LOW", "LOW MID", "HIGH MID", "HIGH" };
    for (int b = 0; b < 4; ++b)
    {
        auto a = knobs[(size_t) (3 + 2 * b)].s.getBounds().getUnion (knobs[(size_t) (4 + 2 * b)].s.getBounds());
        g.setColour (text); g.setFont (FontOptions (12.5f, Font::bold));
        g.drawText (bn[b], a.withHeight (16).translated (0, -36), Justification::centred);
        if (b > 0) { g.setColour (panelEdge); g.drawVerticalLine (a.getX() - 2, (float) a.getY() - 36, (float) a.getBottom()); }
    }
    for (size_t k = 0; k < knobs.size(); ++k)
    {
        g.setColour (dim.brighter (0.4f)); g.setFont (FontOptions (11.0f, Font::bold));
        g.drawText (knobs[k].name, knobs[k].s.getBounds().withHeight (16).translated (0, -16).expanded (8, 0), Justification::centred);
    }
}
