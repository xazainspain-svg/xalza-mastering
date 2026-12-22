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

void ScopeDisplay::paint (Graphics& g)
{
    using namespace xazaui;
    auto r = getLocalBounds().toFloat();
    g.setColour (background); g.fillRect (r);
    auto meters = r.removeFromRight (250).reduced (12, 8);
    auto sq = r.reduced (8);
    const float side = jmin (sq.getWidth(), sq.getHeight());
    sq = Rectangle<float> (side, side).withCentre (sq.getCentre());
    const auto c = sq.getCentre();
    const float rad = side * 0.5f;
    g.setColour (panelEdge);
    g.drawEllipse (sq, 1.0f);
    g.drawLine (c.x - rad, c.y, c.x + rad, c.y, 1.0f);
    g.drawLine (c.x, c.y - rad, c.x, c.y + rad, 1.0f);
    g.drawLine (c.x - rad * 0.707f, c.y - rad * 0.707f, c.x + rad * 0.707f, c.y + rad * 0.707f, 0.6f);
    g.drawLine (c.x + rad * 0.707f, c.y - rad * 0.707f, c.x - rad * 0.707f, c.y + rad * 0.707f, 0.6f);
    g.setColour (dim); g.setFont (FontOptions (10.0f));
    g.drawText ("M", (int) c.x - 6, (int) (c.y - rad) - 1, 12, 12, Justification::centred);
    g.drawText ("L", (int) (c.x - rad * 0.707f) - 14, (int) (c.y - rad * 0.707f) - 12, 12, 12, Justification::centred);
    g.drawText ("R", (int) (c.x + rad * 0.707f) + 2, (int) (c.y - rad * 0.707f) - 12, 12, 12, Justification::centred);
    // points: x = side (L - R), y = mid (L + R), auto-scaled to the recent peak
    auto& sc = proc.engine.scope;
    const int w = sc.write.load (std::memory_order_acquire);
    float pk = 1.0e-4f;
    for (int i = 0; i < xaza::wide::Scope::size; ++i) pk = jmax (pk, std::abs (sc.l[(size_t) i].load (std::memory_order_relaxed)), std::abs (sc.r[(size_t) i].load (std::memory_order_relaxed)));
    const float k = rad * 0.70710678f / pk;
    for (int i = 0; i < xaza::wide::Scope::size; ++i)
    {
        const int idx = (w + i) & (xaza::wide::Scope::size - 1);
        const float l = sc.l[(size_t) idx].load (std::memory_order_relaxed), rr = sc.r[(size_t) idx].load (std::memory_order_relaxed);
        const float x = c.x + (l - rr) * 0.70710678f * k, y = c.y - (l + rr) * 0.70710678f * k;
        g.setColour (green.withAlpha (0.15f + 0.6f * (float) i / xaza::wide::Scope::size));
        g.fillRect (x, y, 1.6f, 1.6f);
    }
    // correlation bars
    auto bar = [&] (Rectangle<float> a, const char* label, float v)
    {
        g.setColour (dim); g.setFont (FontOptions (11.0f, Font::bold)); g.drawText (label, a.removeFromTop (16).toNearestInt(), Justification::centredLeft);
        auto b = a.removeFromTop (14);
        g.setColour (panelEdge); g.fillRect (b);
        const float cx = b.getX() + (v + 1.0f) * 0.5f * b.getWidth();
        g.setColour (v < 0.0f ? red : green);
        g.fillRect (jmin (cx, b.getCentreX()), b.getY(), std::abs (cx - b.getCentreX()), b.getHeight());
        g.setColour (text.withAlpha (0.6f)); g.drawVerticalLine ((int) b.getCentreX(), b.getY() - 2, b.getBottom() + 2);
        g.setColour (dim); g.setFont (FontOptions (9.0f));
        auto lbl = a.removeFromTop (12);
        g.drawText ("-1", lbl.toNearestInt(), Justification::centredLeft); g.drawText ("0", lbl.toNearestInt(), Justification::centred); g.drawText ("+1", lbl.toNearestInt(), Justification::centredRight);
        g.setColour (text); g.setFont (FontOptions (20.0f, Font::bold));
        g.drawText (String (v, 2), a.removeFromTop (26).toNearestInt(), Justification::centredLeft);
    };
    bar (meters.removeFromTop (80), "INPUT CORRELATION", proc.engine.inCorrelation.load());
    meters.removeFromTop (12);
    bar (meters.removeFromTop (80), "OUTPUT CORRELATION", proc.engine.outCorrelation.load());
    meters.removeFromTop (12);
    g.setColour (dim); g.setFont (FontOptions (10.0f));
    g.drawFittedText ("The mono sum (L+R) is the input's by construction: widening adds only side signal.", meters.removeFromTop (40).toNearestInt(), Justification::topLeft, 3);
}

StereoWidenerEditor::StereoWidenerEditor (StereoWidenerProcessor& p) : AudioProcessorEditor (p), proc (p), display (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);
    content.addAndMakeVisible (display);
    display.setTooltip ("Vector scope of the output (vertical = mid, horizontal = side) and input / output correlation.");

    preset.setTextWhenNothingSelected ("Presets");
    int id = 1; for (const auto& f : StereoWidenerProcessor::factoryPresets()) preset.addItem (f.name, id++);
    preset.onChange = [this] { proc.applyFactoryPreset (preset.getSelectedId() - 1); };
    content.addAndMakeVisible (preset);
    mode.addItemList ({ "Haas", "Diffuse" }, 1);
    modeAtt = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (proc.state, "mode", mode);
    mode.setTooltip ("Haas: delayed copy of the mid as side (complementary combs in L and R). Diffuse: allpass network (flat side spectrum, finer ripple).");
    content.addAndMakeVisible (mode);

    const char* ids[] = { "amount", "delay", "size", "lowcut", "highcut", "width", "output" };
    const char* names[] = { "AMOUNT", "HAAS DELAY", "DIFFUSE SIZE", "LOW CUT", "HIGH CUT", "WIDTH", "OUTPUT" };
    const char* tips[] = { "Level of the generated side relative to the mid.", "Delay of the Haas copy.", "Scales the allpass delays of the Diffuse network.",
                           "Nothing below this frequency is widened (low end stays as it was).", "Upper limit of the widened band.",
                           "Gain of the side already in the source (0 % mono, 200 % double).", "Output gain." };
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

StereoWidenerEditor::~StereoWidenerEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void StereoWidenerEditor::resized()
{
    content.setBounds (0, 0, designW, designH);
    content.setTransform (AffineTransform::scale ((float) getWidth() / designW, (float) getHeight() / designH));
    auto header = Rectangle<int> (0, 0, designW, 56).reduced (16, 14);
    preset.setBounds (header.removeFromRight (220));

    auto body = Rectangle<int> (0, 56, designW, designH - 56).reduced (16, 12);
    auto controls = body.removeFromBottom (200);
    body.removeFromBottom (12);
    dispBox = body;
    display.setBounds (dispBox.reduced (10).withTrimmedTop (18));
    wideBox = controls.removeFromLeft (420); controls.removeFromLeft (12);
    outBox = controls.removeFromRight (240); controls.removeFromRight (12);
    rangeBox = controls;
    auto row = [this] (Rectangle<int> box, std::initializer_list<int> ks, int skipTop)
    {
        auto r = box.reduced (10).withTrimmedTop (skipTop);
        const int w = r.getWidth() / (int) ks.size();
        for (int k : ks) { auto c = r.removeFromLeft (w).reduced (3, 2); c.removeFromTop (16); knobs[(size_t) k].s.setBounds (c); }
    };
    mode.setBounds (wideBox.getRight() - 130, wideBox.getY() + 6, 120, 22);
    row (wideBox, { 0, 1, 2 }, 22);
    row (rangeBox, { 3, 4 }, 22);
    row (outBox, { 5, 6 }, 22);
}

void StereoWidenerEditor::timerCallback()
{
    auto fall = [] (float c, float v) { return v >= c ? v : jmax (v, c - 1.5f); };
    inPk = fall (inPk, proc.engine.inputPeakDb.load());
    outPk = fall (outPk, proc.engine.outputPeakDb.load());
    display.repaint();
    repaint (0, 0, designW, 56);
}

void StereoWidenerEditor::paint (Graphics& g)
{
    using namespace xazaui;
    g.fillAll (background);
    g.addTransform (content.getTransform());
    g.setColour (text); g.setFont (FontOptions (19.0f, Font::bold));
    g.drawText ("XAZA STEREO WIDENER", 16, 8, 320, 24, Justification::centredLeft);
    g.setColour (green); g.setFont (FontOptions (10.0f));
    g.drawText ("XAZAINSPAIN AUDIO TECHNOLOGIES", 16, 30, 300, 14, Justification::centredLeft);
    g.setColour (dim); g.setFont (FontOptions (11.0f));
    g.drawText ("mono-compatible widening  |  latency 0", 300, 12, 300, 14, Justification::centredLeft);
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
    box (dispBox, "OUTPUT IMAGE");
    box (wideBox, "WIDENING");
    box (rangeBox, "FREQUENCY RANGE");
    box (outBox, "OUTPUT");
    for (size_t k = 0; k < knobs.size(); ++k)
    {
        const bool main = k == 0 || k == 5;
        g.setColour (main ? text : dim.brighter (0.4f)); g.setFont (FontOptions (main ? 12.5f : 11.0f, Font::bold));
        g.drawText (knobs[k].name, knobs[k].s.getBounds().withHeight (16).translated (0, -16).expanded (8, 0), Justification::centred);
    }
}
