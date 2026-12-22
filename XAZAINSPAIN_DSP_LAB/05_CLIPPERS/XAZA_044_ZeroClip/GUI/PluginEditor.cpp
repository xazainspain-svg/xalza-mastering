#include "PluginEditor.h"

using namespace juce;


namespace
{
using namespace xaza::zcl;
const juce::Colour harmEven (xazaui::serA), harmOdd (xazaui::serB);
}

using namespace juce;

void CurveView::paint (Graphics& g)
{
    using namespace xazaui;
    XAZA_SCREEN;
    const auto all = getLocalBounds().toFloat();
    screenBox (g, all);
    const auto p = proc.readParams();
    auto area = all.reduced (14.0f, 12.0f);
    auto left = area.removeFromLeft (area.getWidth() * 0.42f);
    area.removeFromLeft (20.0f);

    // clip curve (input gain applied), input / output +-1.5
    g.setColour (dim); g.setFont (xazaui::uiFont (11.0f, Font::bold));
    g.drawText ("CLIP CURVE (input applied)", left.removeFromTop (16).toNearestInt(), Justification::centredLeft);
    auto sq = left.reduced (4.0f);
    const float side = std::min (sq.getWidth(), sq.getHeight());
    sq = sq.withSizeKeepingCentre (side, side);
    xazaui::screenFill (g, sq);
    g.setColour (panelEdge); g.drawRect (sq); g.drawLine (sq.getCentreX(), sq.getY(), sq.getCentreX(), sq.getBottom()); g.drawLine (sq.getX(), sq.getCentreY(), sq.getRight(), sq.getCentreY());
    auto map = [&] (double x, double y) { return Point<float> (sq.getCentreX() + (float) (x / 1.5) * side * 0.5f, sq.getCentreY() - (float) (jlimit (-1.5, 1.5, y) / 1.5) * side * 0.5f); };
    g.setColour (dim.withAlpha (0.5f)); g.drawLine (Line<float> (map (-1.5, -1.5), map (1.5, 1.5)), 1.0f);
    Path pa;
    for (int i = 0; i <= 240; ++i)
    {
        const double x = -1.5 + 3.0 * i / 240.0, y = transfer (p, x);
        if (i == 0) pa.startNewSubPath (map (x, y)); else pa.lineTo (map (x, y));
    }
    xazaui::strokeTrace (g, pa, green, 2.0f);

    // harmonics of a -6 dBFS sine through the static curve (exact DFT of one period)
    g.setColour (dim); g.setFont (xazaui::uiFont (11.0f, Font::bold));
    g.drawText ("HARMONICS OF A 0 dBFS SINE (dBc, curve only)", area.removeFromTop (16).toNearestInt(), Justification::centredLeft);
    constexpr int N = 512, H = 9;
    double re[H + 1] {}, im[H + 1] {};
    for (int k = 0; k < N; ++k)
    {
        const double th = twoPi * k / N, y = transfer (p, std::sin (th));
        for (int h = 1; h <= H; ++h) { re[h] += y * std::cos (h * th); im[h] += y * std::sin (h * th); }
    }
    const double fund = std::hypot (re[1], im[1]);
    auto plot = area.reduced (34.0f, 4.0f).withTrimmedBottom (14.0f);
    auto dbToY = [&] (double db) { return jmap ((float) jlimit (-120.0, 0.0, db), -120.0f, 0.0f, plot.getBottom(), plot.getY()); };
    g.setFont (xazaui::uiFont (10.0f));
    for (double db = 0.0; db >= -120.0; db -= 20.0)
    {
        const float y = dbToY (db);
        g.setColour (panelEdge); g.drawHorizontalLine ((int) y, plot.getX(), plot.getRight());
        g.setColour (dim.withAlpha (0.7f)); g.drawText (String ((int) db), (int) plot.getX() - 32, (int) y - 6, 28, 12, Justification::centredRight);
    }
    const float slot = plot.getWidth() / (H - 1);
    for (int h = 2; h <= H; ++h)
    {
        const double v = gainToDb (std::max (std::hypot (re[h], im[h]) / std::max (fund, 1.0e-12), 1.0e-9));
        auto r = Rectangle<float> (plot.getX() + slot * (float) (h - 2) + slot * 0.2f, dbToY (v), slot * 0.6f, plot.getBottom() - dbToY (v));
        g.setColour ((h % 2 == 0 ? harmEven : harmOdd).withAlpha (0.85f)); g.fillRect (r);
        if (v > -119.0) { g.setColour (text); g.drawText (String (roundToInt (v)), (int) r.getX() - 8, (int) r.getY() - 14, (int) r.getWidth() + 16, 12, Justification::centred); }
        g.setColour (dim); g.drawText ("H" + String (h), (int) (plot.getX() + slot * (float) (h - 2)), (int) plot.getBottom() + 2, (int) slot, 12, Justification::centred);
    }
}

ZeroClipEditor::ZeroClipEditor (ZeroClipProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);
    content.addAndMakeVisible (visual);
    content.addAndMakeVisible (assist);
    content.addAndMakeVisible (curve);
    setupKnob (input, "INPUT", "Gain into the clipper (0-24 dB). Below the ceiling Hard is linear with this gain.", "input", xazaui::onPanel (harmEven));
    setupKnob (ceiling, "CEILING", "Clip level (-12 to 0 dBFS).", "ceiling", xazaui::onPanel (harmEven));
    setupKnob (output, "OUTPUT", "Output gain.", "output", xazaui::green);
    shape.addItemList ({ "Hard", "Cubic", "Tanh", "Algebraic" }, 1);
    shape.setTooltip ("Hard: flat top. Cubic: rounded, reaches the ceiling at 1.5x. Tanh and Algebraic: approach the ceiling (Algebraic more gently).");
    shapeAtt = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (proc.state, "shape", shape);
    content.addAndMakeVisible (shape);
    quality.addItemList ({ "OS Off", "OS 2x", "OS 4x", "OS 8x" }, 1);
    quality.setTooltip ("Off: zero latency, peaks exactly at the ceiling, most aliasing. 2x/4x/8x: minimum-phase IIR filters, 4-6 samples of latency at 48 kHz (reported to the host), much less aliasing; filter ringing can carry peaks past the ceiling.");
    qualityAtt = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (proc.state, "os", quality);
    setupKnob (mix, "MIX", "Blend of clipped and unclipped signal (both through the same filters).", "mix", xazaui::green);
    content.addAndMakeVisible (quality);
    delta.setTooltip ("Listen only to what the clipper removes.");
    match.setTooltip ("Output divided by the input gain: quiet material keeps its level, so you compare clipping at equal level.");
    deltaAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.state, "delta", delta);
    matchAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.state, "match", match);
    content.addAndMakeVisible (delta); content.addAndMakeVisible (match);
    int id = 1;
    for (const auto& fp : ZeroClipProcessor::factoryPresets()) presets.addItem (fp.name, id++);
    presets.setTextWhenNothingSelected ("Factory presets");
    presets.onChange = [this] { proc.applyFactoryPreset (presets.getSelectedId() - 1); };
    content.addAndMakeVisible (presets);
    content.sendLookAndFeelChange();   // value boxes are created before the skin is known
    setResizable (true, true);
    setResizeLimits (fullW * 6 / 10, fullH * 6 / 10, fullW * 2, fullH * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) fullW / fullH);
    setSize (fullW, fullH);
    startTimerHz (30);
}

ZeroClipEditor::~ZeroClipEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void ZeroClipEditor::setupKnob (Knob& k, const char* name, const char* tip, const String& paramId, Colour c)
{
    k.slider.setTextBoxStyle (Slider::TextBoxBelow, false, 74, 18);
    k.slider.setTooltip (tip);
    k.slider.setColour (Slider::rotarySliderFillColourId, c);
    k.label.setText (name, dontSendNotification);
    k.label.setJustificationType (Justification::centred);
    k.label.setFont (xazaui::uiFont (11.0f, Font::bold));
    k.attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.state, paramId, k.slider);
    content.addAndMakeVisible (k.slider);
    content.addAndMakeVisible (k.label);
}

void ZeroClipEditor::resized()
{
    content.setBounds (0, 0, fullW, fullH);
    assist.setBounds ({});   // not part of the arrangement
    content.setTransform (AffineTransform::scale ((float) getWidth() / fullW, (float) getHeight() / fullH));
    auto header = Rectangle<int> (0, 0, designW, 56).reduced (16, 12);
    presets.setBounds (header.removeFromRight (220));
    auto body = Rectangle<int> (0, 56, designW, designH - 56).reduced (16, 10);
    sideArea = body.removeFromRight (150);
    body.removeFromRight (12);
    auto strip = body.removeFromBottom (150);
    body.removeFromBottom (8);
    curve.setBounds (body);
    harmArea = strip.removeFromLeft ((strip.getWidth() - 10) * 2 / 3); strip.removeFromLeft (10);
    shapeArea = strip;
    auto place = [] (Knob& k, Rectangle<int> r) { r = r.reduced (4, 0); k.label.setBounds (r.removeFromTop (14)); k.slider.setBounds (r); };
    {
        auto a = harmArea.reduced (6, 6); a.removeFromTop (18);
        const int w = a.getWidth() / 4;
        place (input, a.removeFromLeft (w)); place (ceiling, a.removeFromLeft (w));
        auto c1 = a.removeFromLeft (w).reduced (6, 0); c1.removeFromTop (30);
        shape.setBounds (c1.removeFromTop (26)); c1.removeFromTop (14); quality.setBounds (c1.removeFromTop (26));
        auto c2 = a.reduced (6, 0); c2.removeFromTop (30);
        delta.setBounds (c2.removeFromTop (26)); c2.removeFromTop (14); match.setBounds (c2.removeFromTop (26));
        auto b = shapeArea.reduced (6, 6); b.removeFromTop (18);
        place (mix, b.removeFromLeft (b.getWidth() / 2)); place (output, b);
    }
    auto s = sideArea.reduced (10, 8);
    s.removeFromTop (18);
    visual.place (content, Rectangle<int> (0, 56, designW, designH - 56).reduced (16, 10), { &harmArea, &shapeArea, &sideArea });
    assist.place (16, fullH - assist.height, fullW - 32);
}

void ZeroClipEditor::timerCallback()
{
    auto& m = proc.meters();
    auto fall = [] (float current, float v) { return v >= current ? v : jmax (v, current - 1.5f); };
    inPeak = fall (inPeak, m.inPeakDb.load());
    outPk = fall (outPk, m.outPeakDb.load());
    colPk = fall (colPk, m.colourDb.load());
    curve.repaint();
    repaint (sideArea.transformedBy (content.getTransform()));
}

void ZeroClipEditor::paint (Graphics& g)
{
    using namespace xazaui;
    g.addTransform (content.getTransform());
    lnf.paintFace (g, content, fullW, fullH);
    const std::pair<Rectangle<int>, const char*> groups[] = { { harmArea, "CLIPPER" }, { shapeArea, "OUTPUT" }, { sideArea, "METERS" } };
    int i = 0;
    for (const auto& [a, name] : groups)
    {
        panelBox (g, a, name, i);
        ++i;
    }
    auto s = sideArea.reduced (10, 8);
    s.removeFromTop (24);
    auto line = [&] (const String& name, float value)
    {
        auto r = s.removeFromTop (32);
        g.setColour (dim); g.setFont (xazaui::uiFont (10.0f, Font::bold)); g.drawText (name, r.removeFromTop (13), Justification::centredLeft);
        g.setColour (value > -0.1f ? red : text); g.setFont (xazaui::uiFont (14.0f, Font::bold));
        g.drawText (value <= -119.0f ? String ("-inf") : String (value, 1) + " dBFS", r, Justification::centredLeft);
    };
    line ("IN PEAK", inPeak);
    line ("OUT PEAK", outPk);
    line ("REMOVED PEAK", colPk);
    g.setColour (dim); g.setFont (xazaui::uiFont (10.0f, Font::bold));
    g.drawText ("LATENCY  " + String (proc.latencySamples()) + " smp", s.removeFromTop (16), Justification::centredLeft);
}
