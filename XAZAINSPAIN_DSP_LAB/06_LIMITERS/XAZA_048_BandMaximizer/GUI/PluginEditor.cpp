#include "PluginEditor.h"

using namespace juce;


namespace
{
using namespace xaza::bmx;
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

    // live gain reduction per band and of the final stage
    const Colour c1 = harmEven, c2 = harmOdd;
    auto& m = proc.meters();
    g.setColour (dim); g.setFont (xazaui::uiFont (11.0f, Font::bold));
    g.drawText ("GAIN REDUCTION (dB)   bands x Spectral, then final", left.removeFromTop (16).toNearestInt(), Justification::centredLeft);
    auto meter = left.reduced (4.0f).withTrimmedBottom (16.0f).withTrimmedLeft (24.0f);
    xazaui::screenFill (g, meter);
    auto gy = [&] (double db) { return jmap ((float) jlimit (0.0, 12.0, -db), 0.0f, 12.0f, meter.getY(), meter.getBottom()); };
    g.setFont (xazaui::uiFont (10.0f));
    for (double db : { 0.0, -3.0, -6.0, -9.0, -12.0 })
    {
        g.setColour (panelEdge); g.drawHorizontalLine ((int) gy (db), meter.getX(), meter.getRight());
        g.setColour (dim.withAlpha (0.7f)); g.drawText (String ((int) db), (int) meter.getX() - 26, (int) gy (db) - 6, 22, 12, Justification::centredRight);
    }
    const char* names[] = { "<120", "120+", "400+", "1.2k+", "3.5k+", "9k+", "FINAL" };
    const float slot = meter.getWidth() / (float) (numBands + 1);
    for (int k = 0; k <= numBands; ++k)
    {
        const double gr = k < numBands ? (double) m.bandGrDb[(size_t) k].load() : (double) m.finalGrDb.load();
        auto r = Rectangle<float> (meter.getX() + slot * k + slot * 0.2f, meter.getY(), slot * 0.6f, gy (gr) - meter.getY());
        g.setColour ((k < numBands ? c1 : c2).withAlpha (0.85f)); g.fillRect (r);
        g.setColour (dim); g.drawText (names[k], (int) (meter.getX() + slot * k), (int) meter.getBottom() + 2, (int) slot, 12, Justification::centred);
    }

    // history (10 s)
    g.setColour (dim); g.setFont (xazaui::uiFont (11.0f, Font::bold));
    xazaui::keyText (g, "GAIN REDUCTION HISTORY (10 s)   *deepest band*   *final*", area.removeFromTop (16), Justification::centredLeft, { c1, c2 });
    auto plot = area.reduced (34.0f, 4.0f).withTrimmedBottom (14.0f);
    xazaui::screenFill (g, plot);
    auto hy = [&] (double db) { return jmap ((float) jlimit (0.0, 12.0, -db), 0.0f, 12.0f, plot.getY(), plot.getBottom()); };
    g.setFont (xazaui::uiFont (10.0f));
    for (double db : { 0.0, -3.0, -6.0, -9.0, -12.0 })
    {
        g.setColour (panelEdge); g.drawHorizontalLine ((int) hy (db), plot.getX(), plot.getRight());
        g.setColour (dim.withAlpha (0.7f)); g.drawText (String ((int) db), (int) plot.getX() - 32, (int) hy (db) - 6, 28, 12, Justification::centredRight);
    }
    for (int k = 0; k < 2; ++k)
    {
        const auto& h = k == 0 ? h1 : h2;
        Path pa;
        for (int i = 0; i < histLen; ++i)
        {
            const float x = plot.getX() + plot.getWidth() * (float) i / (float) (histLen - 1);
            const auto pt = Point<float> (x, hy (h[(size_t) ((pos + i) % histLen)]));
            if (i == 0) pa.startNewSubPath (pt); else pa.lineTo (pt);
        }
        g.setColour (k == 0 ? c1 : c2); g.strokePath (pa, PathStrokeType (1.6f));
    }
    g.setColour (dim); g.drawText ("-10 s", (int) plot.getX(), (int) plot.getBottom() + 2, 40, 12, Justification::centredLeft);
    g.drawText ("now", (int) plot.getRight() - 40, (int) plot.getBottom() + 2, 40, 12, Justification::centredRight);
    ignoreUnused (p);
}

BandMaximizerEditor::BandMaximizerEditor (BandMaximizerProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);
    content.addAndMakeVisible (visual);
    content.addAndMakeVisible (assist);
    content.addAndMakeVisible (curve);
    setupKnob (input, "INPUT", "Gain into the maximizer (0-24 dB).", "input", xazaui::dim);
    setupKnob (spectral, "SPECTRAL", "How much of the limiting happens in six bands before the final limiter. 0 = broadband limiting only; higher = a loud band no longer pulls the others down (less pumping and modulation).", "spectral", xazaui::onPanel (harmEven));
    setupKnob (release, "RELEASE", "Release of the band limiters and the final limiter (5-1000 ms).", "release", xazaui::onPanel (harmEven));
    setupKnob (adaptive, "ADAPTIVE", "Scales each band's release with its frequency: low bands slower (less bass distortion), high bands faster.", "adaptive", xazaui::onPanel (harmEven));
    setupKnob (ceiling, "CEILING", "Output ceiling: every sample stays at or below it (sample peak; use 045 for true peak).", "ceiling", xazaui::green);
    setupKnob (link, "LINK", "Stereo link, per band and in the final stage.", "link", xazaui::green);
    delta.setTooltip ("Listen to what the maximizer removes.");
    deltaAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.state, "delta", delta);
    content.addAndMakeVisible (delta);
    int id = 1;
    for (const auto& fp : BandMaximizerProcessor::factoryPresets()) presets.addItem (fp.name, id++);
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

BandMaximizerEditor::~BandMaximizerEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void BandMaximizerEditor::setupKnob (Knob& k, const char* name, const char* tip, const String& paramId, Colour c)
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

void BandMaximizerEditor::resized()
{
    content.setBounds (0, 0, fullW, fullH);
    assist.setBounds ({});   // not part of the arrangement
    content.setTransform (AffineTransform::scale ((float) getWidth() / fullW, (float) getHeight() / fullH));
    auto header = Rectangle<int> (0, 0, designW, 56).reduced (16, 12);
    presets.setBounds (header.removeFromRight (220));
    auto body = Rectangle<int> (0, 56, designW, designH - 56).reduced (16, 10);
    sideArea = body.removeFromRight (200);
    body.removeFromRight (12);
    auto strip = body.removeFromBottom (150);
    body.removeFromBottom (8);
    curve.setBounds (body);
    harmArea = strip.removeFromLeft ((strip.getWidth() - 10) * 62 / 100); strip.removeFromLeft (10);
    shapeArea = strip;
    auto place = [] (Knob& k, Rectangle<int> r) { r = r.reduced (3, 0); k.label.setBounds (r.removeFromTop (14)); k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, juce::jmin (74, r.getWidth()), 18); k.slider.setBounds (r); };
    {
        auto a = harmArea.reduced (6, 6); a.removeFromTop (18);
        const int w = a.getWidth() / 3;
        place (spectral, a.removeFromLeft (w)); place (release, a.removeFromLeft (w)); place (adaptive, a);
        auto b = shapeArea.reduced (6, 6); b.removeFromTop (18);
        place (input, b.removeFromLeft (b.getWidth() / 2));
        auto d = b.reduced (16, 0); d.removeFromTop (44); delta.setBounds (d.removeFromTop (28));
    }
    auto s = sideArea.reduced (10, 8);
    s.removeFromTop (18);
    {
        auto row = s.removeFromTop (96);
        place (ceiling, row.removeFromLeft (row.getWidth() / 2)); place (link, row);
    }
    visual.place (content, Rectangle<int> (0, 56, designW, designH - 56).reduced (16, 10), { &harmArea, &shapeArea, &sideArea });
    assist.place (16, fullH - assist.height, fullW - 32);
}

void BandMaximizerEditor::timerCallback()
{
    auto& m = proc.meters();
    auto fall = [] (float current, float v) { return v >= current ? v : jmax (v, current - 1.5f); };
    inPeak = fall (inPeak, m.inPeakDb.load());
    outPk = fall (outPk, m.outPeakDb.load());
    float deepest = 0.0f;
    for (const auto& b : m.bandGrDb) deepest = jmin (deepest, b.load());
    curve.push (deepest, m.finalGrDb.load());
    curve.repaint();
    repaint (sideArea.transformedBy (content.getTransform()));
}

void BandMaximizerEditor::paint (Graphics& g)
{
    using namespace xazaui;
    g.addTransform (content.getTransform());
    lnf.paintFace (g, content, fullW, fullH);
    const std::pair<Rectangle<int>, const char*> groups[] = { { harmArea, "BANDS" }, { shapeArea, "INPUT / MONITOR" }, { sideArea, "OUTPUT" } };
    int i = 0;
    for (const auto& [a, name] : groups)
    {
        panelBox (g, a, name, i);
        ++i;
    }
    auto s = sideArea.reduced (10, 8);
    s.setY (link.slider.getBottom() + 12);
    auto line = [&] (const String& name, float value)
    {
        auto r = s.removeFromTop (32);
        g.setColour (dim); g.setFont (xazaui::uiFont (10.0f, Font::bold)); g.drawText (name, r.removeFromTop (13), Justification::centredLeft);
        g.setColour (value > -0.1f ? red : text); g.setFont (xazaui::uiFont (14.0f, Font::bold));
        g.drawText (value <= -119.0f ? String ("-inf") : String (value, 1) + " dBFS", r, Justification::centredLeft);
    };
    line ("IN PEAK", inPeak);
    line ("OUT PEAK", outPk);
    auto lufs = [&] (const String& name, float value)
    {
        auto r = s.removeFromTop (32);
        g.setColour (dim); g.setFont (xazaui::uiFont (10.0f, Font::bold)); g.drawText (name, r.removeFromTop (13), Justification::centredLeft);
        g.setColour (text); g.setFont (xazaui::uiFont (14.0f, Font::bold));
        g.drawText (value <= -119.0f ? String ("-inf") : String (value, 1) + " LUFS", r, Justification::centredLeft);
    };
    lufs ("SHORT-TERM", proc.meters().shortTermLufs.load());
    lufs ("INTEGRATED", proc.meters().integratedLufs.load());
    
    g.setColour (dim); g.setFont (xazaui::uiFont (10.0f, Font::bold));
    g.drawText ("LATENCY  " + String (proc.latencySamples()) + " smp", s.removeFromTop (16), Justification::centredLeft);
}
