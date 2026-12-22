#include "PluginEditor.h"

using namespace juce;


PrecisionClipEditor::PrecisionClipEditor (PrecisionClipProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);
    content.addAndMakeVisible (visual);
    content.addAndMakeVisible (assist);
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

    content.sendLookAndFeelChange();   // value boxes are created before the skin is known
    setResizable (true, true);
    setResizeLimits (fullW * 6 / 10, fullH * 6 / 10, fullW * 2, fullH * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) fullW / fullH);
    setSize (fullW, fullH);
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
    k.label.setFont (xazaui::uiFont (11.0f, Font::bold));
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
    content.setBounds (0, 0, fullW, fullH);
    assist.setBounds ({});   // not part of the arrangement
    content.setTransform (AffineTransform::scale ((float) getWidth() / fullW, (float) getHeight() / fullH));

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
    visual.place (content, Rectangle<int> (0, 56, designW, designH - 56).reduced (16, 10), { &curveArea, &historyArea, &meterArea });
    assist.place (16, fullH - assist.height, fullW - 32);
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
    g.addTransform (content.getTransform());
    lnf.paintFace (g, content, fullW, fullH);

    // transfer curve (input dBFS -> output, linear amplitude axes from -1.2 T .. +1.2 T)
    auto ca = curveArea.toFloat();
    {
    XAZA_SCREEN;
    screenBox (g, ca);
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
    xazaui::strokeTrace (g, curvePath, green, 2.2f);
    const double inLin = std::pow (10.0, inPeak / 20.0);
    if (inPeak > -60.0)
    {
        const auto dot = Point<float> (toX (jmin (inLin, range)), toY (proc.transferCurve (jmin (inLin, range))));
        g.setColour (text); g.fillEllipse (Rectangle<float> (8, 8).withCentre (dot));
    }
    g.setColour (dim); g.setFont (xazaui::uiFont (11.0f));
    g.drawText ("TRANSFER", ca.reduced (8).toNearestInt(), Justification::topLeft);
    g.drawText ("ceiling " + String (Decibels::gainToDecibels (T), 1) + " dB", ca.reduced (8).toNearestInt(), Justification::topRight);
    }

    // clip-depth history: bars downward from the top = dB removed by the clipper
    auto ha = historyArea.toFloat();
    {
    XAZA_SCREEN;
    screenBox (g, ha);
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
    }

    // meters
    auto ma = meterArea.toFloat();
    panelBox (g, ma);
    auto row = [&] (int i, const String& name, float value, const String& unit, float norm, Colour c)
    {
        auto r = ma.reduced (10.0f, 6.0f).withHeight (22.0f).translated (0, 23.0f * (float) i);
        g.setColour (dim); g.setFont (xazaui::uiFont (11.0f));
        g.drawText (name, r.withWidth (82.0f), Justification::centredLeft);
        g.setColour (text);
        g.drawText (value <= -119.0f ? String ("-inf") : String (value, 1) + unit, r.removeFromRight (64.0f), Justification::centredRight);
        auto bar = r.withTrimmedLeft (84.0f).reduced (2.0f, 7.0f);
        xazaui::screenFill (g, bar);
        g.setColour (c); g.fillRect (bar.withWidth (bar.getWidth() * jlimit (0.0f, 1.0f, norm)));
    };
    row (0, "IN PEAK", inPeak, " dB", (inPeak + 48.0f) / 54.0f, green);
    row (1, "OUT TP", outTp, " dB", (outTp + 48.0f) / 48.0f, outTp > -0.1f ? warn : green);
    row (2, "CLIP", depth, " dB", -depth / 12.0f, warn);
    row (3, "CLIPPED", clipPct, " %", clipPct / 25.0f, warn);
    row (4, "TP GUARD", guardDb, " dB", -guardDb / 6.0f, warn);
}
