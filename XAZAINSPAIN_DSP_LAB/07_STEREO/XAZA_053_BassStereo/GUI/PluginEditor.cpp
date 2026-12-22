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

void BandDisplay::paint (Graphics& g)
{
    using namespace xazaui;
    auto r = getLocalBounds().toFloat();
    g.setColour (background); g.fillRect (r);
    r = r.reduced (4, 4).withTrimmedBottom (12);
    auto xf = [&] (double f) { return r.getX() + (float) (std::log (f / 20.0) / std::log (1000.0)) * r.getWidth(); };
    g.setFont (FontOptions (9.0f));
    for (double f : { 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0 })
    {
        g.setColour (panelEdge.withAlpha (0.5f)); g.drawVerticalLine ((int) xf (f), r.getY(), r.getBottom());
        g.setColour (dim); g.drawText (f >= 1000.0 ? String (roundToInt (f / 1000.0)) + "k" : String (roundToInt (f)), (int) xf (f) - 15, (int) r.getBottom() + 1, 30, 10, Justification::centred);
    }
    auto v = [this] (const char* id) { return (double) proc.state.getRawParameterValue (id)->load(); };
    const auto xo = proc.engine.ordered ({ v ("f1"), v ("f2"), v ("f3") });
    const double edges[] = { 20.0, xo[0], xo[1], xo[2], 20000.0 };
    const char* wid[] = { "w1", "w2", "w3", "w4" };
    // width scale: 0 % at the bottom, 100 % dashed line, 200 % at the top
    const float top = r.getY() + 34.0f, bot = r.getBottom() - 4.0f;
    auto yw = [&] (double w) { return jmap ((float) jlimit (0.0, 2.0, w), 0.0f, 2.0f, bot, top); };
    g.setColour (dim.withAlpha (0.5f));
    for (float xx = r.getX(); xx < r.getRight(); xx += 8.0f) g.drawHorizontalLine ((int) yw (1.0), xx, xx + 4.0f);
    g.setColour (dim); g.drawText ("100 %", (int) r.getRight() - 40, (int) yw (1.0) - 11, 38, 10, Justification::centredRight);
    g.drawText ("mono", (int) r.getRight() - 40, (int) bot - 11, 38, 10, Justification::centredRight);
    for (int k = 0; k < xaza::bst::numBands; ++k)
    {
        const float x0 = xf (edges[k]), x1 = xf (edges[k + 1]);
        const double w = v (wid[k]) * 0.01;
        auto col = w < 0.999 ? warn : (w > 1.001 ? green : dim);
        g.setColour (col.withAlpha (0.22f)); g.fillRect (x0 + 2, yw (w), x1 - x0 - 4, bot - yw (w));
        g.setColour (col); g.drawHorizontalLine ((int) yw (w), x0 + 2, x1 - 2);
        if (k > 0) { g.setColour (text.withAlpha (0.7f)); g.drawVerticalLine ((int) x0, r.getY(), r.getBottom()); g.drawText (String (roundToInt (edges[k])) + " Hz", (int) x0 + 3, (int) bot - 12, 50, 10, Justification::centredLeft); }
        // meters
        const float corr = proc.engine.correlation[(size_t) k].load(), sm = proc.engine.sideToMidDb[(size_t) k].load();
        auto mr = Rectangle<float> (x0 + 6, r.getY() + 4, jmax (10.0f, x1 - x0 - 12), 8.0f);
        g.setColour (panelEdge); g.fillRect (mr);
        const float cx = mr.getX() + (corr + 1.0f) * 0.5f * mr.getWidth();
        g.setColour (corr < 0.0f ? red : green); g.fillRect (cx - 2.0f, mr.getY() - 2.0f, 4.0f, mr.getHeight() + 4.0f);
        g.setColour (dim); g.setFont (FontOptions (10.0f));
        if (x1 - x0 > 60)
            g.drawText ("corr " + String (corr, 2) + "   S/M " + (sm <= -119.0f ? String ("-inf") : String (sm, 1)) + " dB", (int) x0 + 4, (int) mr.getBottom() + 3, (int) (x1 - x0) - 8, 12, Justification::centredLeft);
        g.setColour (text); g.setFont (FontOptions (13.0f, Font::bold));
        g.drawText (String (roundToInt (w * 100.0)) + " %", Rectangle<float> (x0, yw (w) - 18.0f, x1 - x0, 16.0f).toNearestInt(), Justification::centred);
    }
}

BassStereoEditor::BassStereoEditor (BassStereoProcessor& p) : AudioProcessorEditor (p), proc (p), display (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);
    content.addAndMakeVisible (display);
    display.setTooltip ("Per band: stereo width (bar; amber narrower, green wider than the source), measured correlation (marker, -1 left .. +1 right) and side/mid level of the output.");

    preset.setTextWhenNothingSelected ("Presets");
    int id = 1; for (const auto& f : BassStereoProcessor::factoryPresets()) preset.addItem (f.name, id++);
    preset.onChange = [this] { proc.applyFactoryPreset (preset.getSelectedId() - 1); };
    content.addAndMakeVisible (preset);
    listen.addItemList ({ "Stereo", "Side only" }, 1);
    listenAtt = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (proc.state, "listen", listen);
    listen.setTooltip ("Side only: hear what is left of the side signal (check that the low end is mono).");
    content.addAndMakeVisible (listen);

    const char* ids[] = { "f1", "f2", "f3", "w1", "w2", "w3", "w4", "output" };
    const char* names[] = { "CROSSOVER 1", "CROSSOVER 2", "CROSSOVER 3", "BAND 1", "BAND 2", "BAND 3", "ABOVE", "OUTPUT" };
    const char* tips[] = { "Top of band 1 (4th-order Linkwitz-Riley).", "Top of band 2.", "Top of band 3; above it is the 'Above' band.",
                           "Width of band 1 (0 % mono, 100 % unchanged, 200 % side doubled).", "Width of band 2.", "Width of band 3.", "Width above crossover 3.",
                           "Output gain." };
    for (size_t k = 0; k < knobs.size(); ++k)
    {
        auto& kn = knobs[k];
        kn.name = names[k];
        kn.s.setTextBoxStyle (Slider::TextBoxBelow, false, 74, 18);
        kn.s.setTooltip (tips[k]);
        kn.att = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.state, ids[k], kn.s);
        content.addAndMakeVisible (kn.s);
    }

    setResizable (true, true);
    setResizeLimits (designW * 6 / 10, designH * 6 / 10, designW * 2, designH * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) designW / designH);
    setSize (designW, designH);
    startTimerHz (30);
}

BassStereoEditor::~BassStereoEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void BassStereoEditor::resized()
{
    content.setBounds (0, 0, designW, designH);
    content.setTransform (AffineTransform::scale ((float) getWidth() / designW, (float) getHeight() / designH));
    auto header = Rectangle<int> (0, 0, designW, 56).reduced (16, 14);
    preset.setBounds (header.removeFromRight (220));
    header.removeFromRight (10);
    listen.setBounds (header.removeFromRight (110));

    auto body = Rectangle<int> (0, 56, designW, designH - 56).reduced (16, 12);
    auto controls = body.removeFromBottom (200);
    body.removeFromBottom (12);
    dispBox = body;
    display.setBounds (dispBox.reduced (10).withTrimmedTop (18));
    xoBox = controls.removeFromLeft (330); controls.removeFromLeft (12);
    outBox = controls.removeFromRight (130); controls.removeFromRight (12);
    widthBox = controls;
    auto row = [this] (Rectangle<int> box, std::initializer_list<int> ks)
    {
        auto r = box.reduced (10).withTrimmedTop (22);
        const int w = r.getWidth() / (int) ks.size();
        for (int k : ks) { auto c = r.removeFromLeft (w).reduced (3, 2); c.removeFromTop (16); knobs[(size_t) k].s.setBounds (c); }
    };
    row (xoBox, { 0, 1, 2 });
    row (widthBox, { 3, 4, 5, 6 });
    row (outBox, { 7 });
}

void BassStereoEditor::timerCallback()
{
    auto fall = [] (float c, float v) { return v >= c ? v : jmax (v, c - 1.5f); };
    inPk = fall (inPk, proc.engine.inputPeakDb.load());
    outPk = fall (outPk, proc.engine.outputPeakDb.load());
    display.repaint();
    repaint (0, 0, designW, 56);
}

void BassStereoEditor::paint (Graphics& g)
{
    using namespace xazaui;
    g.fillAll (background);
    g.addTransform (content.getTransform());
    g.setColour (text); g.setFont (FontOptions (19.0f, Font::bold));
    g.drawText ("XAZA BASS STEREO", 16, 8, 320, 24, Justification::centredLeft);
    g.setColour (green); g.setFont (FontOptions (10.0f));
    g.drawText ("XAZAINSPAIN AUDIO TECHNOLOGIES", 16, 30, 300, 14, Justification::centredLeft);
    g.setColour (dim); g.setFont (FontOptions (11.0f));
    g.drawText ("stereo width per band  |  latency 0", 300, 12, 300, 14, Justification::centredLeft);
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
    box (dispBox, "WIDTH PER BAND  /  CORRELATION");
    box (xoBox, "CROSSOVERS");
    box (widthBox, "WIDTH");
    box (outBox, "OUTPUT");
    for (size_t k = 0; k < knobs.size(); ++k)
    {
        const bool main = k >= 3 && k <= 6;
        g.setColour (main ? text : dim.brighter (0.4f)); g.setFont (FontOptions (main ? 12.5f : 11.0f, Font::bold));
        g.drawText (knobs[k].name, knobs[k].s.getBounds().withHeight (16).translated (0, -16).expanded (8, 0), Justification::centred);
    }
}
