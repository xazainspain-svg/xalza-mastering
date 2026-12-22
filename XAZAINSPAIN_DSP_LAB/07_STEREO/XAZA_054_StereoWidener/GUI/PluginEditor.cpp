#include "PluginEditor.h"

using namespace juce;


void ScopeDisplay::paint (Graphics& g)
{
    using namespace xazaui;
    XAZA_SCREEN;
    auto r = getLocalBounds().toFloat();
    xazaui::screenFill (g, r);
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
    g.setColour (dim); g.setFont (xazaui::uiFont (10.0f));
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
        g.setColour (dim); g.setFont (xazaui::uiFont (11.0f, Font::bold)); g.drawText (label, a.removeFromTop (16).toNearestInt(), Justification::centredLeft);
        auto b = a.removeFromTop (14);
        g.setColour (panelEdge); g.fillRect (b);
        const float cx = b.getX() + (v + 1.0f) * 0.5f * b.getWidth();
        g.setColour (v < 0.0f ? red : green);
        g.fillRect (jmin (cx, b.getCentreX()), b.getY(), std::abs (cx - b.getCentreX()), b.getHeight());
        g.setColour (text.withAlpha (0.6f)); g.drawVerticalLine ((int) b.getCentreX(), b.getY() - 2, b.getBottom() + 2);
        g.setColour (dim); g.setFont (xazaui::uiFont (9.0f));
        auto lbl = a.removeFromTop (12);
        g.drawText ("-1", lbl.toNearestInt(), Justification::centredLeft); g.drawText ("0", lbl.toNearestInt(), Justification::centred); g.drawText ("+1", lbl.toNearestInt(), Justification::centredRight);
        g.setColour (text); g.setFont (xazaui::uiFont (20.0f, Font::bold));
        g.drawText (String (v, 2), a.removeFromTop (26).toNearestInt(), Justification::centredLeft);
    };
    bar (meters.removeFromTop (80), "INPUT CORRELATION", proc.engine.inCorrelation.load());
    meters.removeFromTop (12);
    bar (meters.removeFromTop (80), "OUTPUT CORRELATION", proc.engine.outCorrelation.load());
    meters.removeFromTop (12);
    g.setColour (dim); g.setFont (xazaui::uiFont (10.0f));
    g.drawFittedText ("The mono sum (L+R) is the input's by construction: widening adds only side signal.", meters.removeFromTop (40).toNearestInt(), Justification::topLeft, 3);
}

StereoWidenerEditor::StereoWidenerEditor (StereoWidenerProcessor& p) : AudioProcessorEditor (p), proc (p), display (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);
    content.addAndMakeVisible (visual);
    content.addAndMakeVisible (assist);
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

    content.sendLookAndFeelChange();   // value boxes are created before the skin is known
    setResizable (true, true);
    setResizeLimits (fullW * 6 / 10, fullH * 6 / 10, fullW * 2, fullH * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) fullW / fullH);
    setSize (fullW, fullH);
    startTimerHz (30);
}

StereoWidenerEditor::~StereoWidenerEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void StereoWidenerEditor::resized()
{
    content.setBounds (0, 0, fullW, fullH);
    assist.setBounds ({});   // not part of the arrangement
    content.setTransform (AffineTransform::scale ((float) getWidth() / fullW, (float) getHeight() / fullH));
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
    visual.place (content, Rectangle<int> (0, 56, designW, designH - 56).reduced (16, 12), { &dispBox, &wideBox, &rangeBox, &outBox });
    assist.place (16, fullH - assist.height, fullW - 32);
}

void StereoWidenerEditor::timerCallback()
{
    auto fall = [] (float c, float v) { return v >= c ? v : jmax (v, c - 1.5f); };
    inPk = fall (inPk, proc.engine.inputPeakDb.load());
    outPk = fall (outPk, proc.engine.outputPeakDb.load());
    display.repaint();
    repaint (0, 0, fullW, 56);
}

void StereoWidenerEditor::paint (Graphics& g)
{
    using namespace xazaui;
    g.addTransform (content.getTransform());
    lnf.paintFace (g, content, fullW, fullH, 300);
    g.setColour (faceInk); g.setFont (xazaui::uiFont (11.0f));
    g.drawText ("mono-compatible widening  |  latency 0", 300, 12, 300, 14, Justification::centredLeft);
    auto pk = [] (float v) { return v <= -119.0f ? String ("-inf") : String (v, 1); };
    g.drawText ("IN " + pk (inPk) + "   OUT " + pk (outPk) + " dBFS", 300, 28, 300, 14, Justification::centredLeft);

    auto box = [&] (Rectangle<int> a, const char* title)
    {
        panelBox (g, a, title);
    };
    box (dispBox, "OUTPUT IMAGE");
    box (wideBox, "WIDENING");
    box (rangeBox, "FREQUENCY RANGE");
    box (outBox, "OUTPUT");
    for (size_t k = 0; k < knobs.size(); ++k)
    {
        const bool main = k == 0 || k == 5;
        g.setColour (main ? text : dim); g.setFont (xazaui::uiFont (main ? 12.5f : 11.0f, Font::bold));
        g.drawText (knobs[k].name, knobs[k].s.getBounds().withHeight (16).translated (0, -16).expanded (8, 0), Justification::centred);
    }
}
