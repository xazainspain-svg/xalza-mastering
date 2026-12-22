#include "PluginEditor.h"

using namespace juce;


namespace
{
using namespace xaza::mbl;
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
    const Colour bandCol[] = { harmEven, green, harmOdd, xazaui::serC };
    auto& m = proc.meters();
    g.setColour (dim); g.setFont (xazaui::uiFont (11.0f, Font::bold));
    g.drawText ("GAIN REDUCTION (dB)", left.removeFromTop (16).toNearestInt(), Justification::centredLeft);
    auto meter = left.reduced (4.0f).withTrimmedBottom (16.0f).withTrimmedLeft (24.0f);
    xazaui::screenFill (g, meter);
    auto gy = [&] (double db) { return jmap ((float) jlimit (0.0, 24.0, -db), 0.0f, 24.0f, meter.getY(), meter.getBottom()); };
    g.setFont (xazaui::uiFont (10.0f));
    for (double db : { 0.0, -6.0, -12.0, -18.0, -24.0 })
    {
        g.setColour (panelEdge); g.drawHorizontalLine ((int) gy (db), meter.getX(), meter.getRight());
        g.setColour (dim.withAlpha (0.7f)); g.drawText (String ((int) db), (int) meter.getX() - 26, (int) gy (db) - 6, 22, 12, Justification::centredRight);
    }
    const char* names[] = { "LOW", "LO-MID", "HI-MID", "HIGH", "FINAL" };
    const float slot = meter.getWidth() / 5.0f;
    for (int k = 0; k < 5; ++k)
    {
        const double gr = k < numBands ? (double) m.bandGrDb[(size_t) k].load() : (double) m.finalGrDb.load();
        auto r = Rectangle<float> (meter.getX() + slot * k + slot * 0.2f, meter.getY(), slot * 0.6f, gy (gr) - meter.getY());
        g.setColour ((k < numBands ? bandCol[k] : text).withAlpha (0.85f)); g.fillRect (r);
        g.setColour (dim); g.drawText (names[k], (int) (meter.getX() + slot * k), (int) meter.getBottom() + 2, (int) slot, 12, Justification::centred);
    }

    // crossover split (LR4 magnitudes; their sum is an allpass)
    g.setColour (dim); g.setFont (xazaui::uiFont (11.0f, Font::bold));
    g.drawText ("BAND SPLIT (LR4, sum = flat)", area.removeFromTop (16).toNearestInt(), Justification::centredLeft);
    auto plot = area.reduced (34.0f, 4.0f).withTrimmedBottom (14.0f);
    xazaui::screenFill (g, plot);
    const double fsv = 48000.0;
    auto fx = [&] (double f) { return plot.getX() + plot.getWidth() * (float) (std::log (f / 20.0) / std::log (1000.0)); };
    auto dy = [&] (double db) { return jmap ((float) jlimit (-48.0, 6.0, db), -48.0f, 6.0f, plot.getBottom(), plot.getY()); };
    g.setFont (xazaui::uiFont (10.0f));
    for (double db : { -36.0, -24.0, -12.0, 0.0 })
    {
        g.setColour (panelEdge); g.drawHorizontalLine ((int) dy (db), plot.getX(), plot.getRight());
        g.setColour (dim.withAlpha (0.7f)); g.drawText (String ((int) db), (int) plot.getX() - 32, (int) dy (db) - 6, 28, 12, Justification::centredRight);
    }
    for (double f : { 100.0, 1000.0, 10000.0 })
    {
        g.setColour (panelEdge); g.drawVerticalLine ((int) fx (f), plot.getY(), plot.getBottom());
        g.setColour (dim); g.drawText (f >= 1000.0 ? String ((int) (f / 1000.0)) + "k" : String ((int) f), (int) fx (f) - 20, (int) plot.getBottom() + 2, 40, 12, Justification::centred);
    }
    std::array<BiquadCoeffs, 3> lp, hp;
    for (int j = 0; j < 3; ++j)
    {
        const double hz = std::min (p.xoHz[(size_t) j], 0.45 * fsv);
        lp[(size_t) j] = designBiquad (FilterType::LowPass, fsv, hz, 0.7071067811865476);
        hp[(size_t) j] = designBiquad (FilterType::HighPass, fsv, hz, 0.7071067811865476);
    }
    for (int k = 0; k < numBands; ++k)
    {
        Path pa;
        for (int i = 0; i <= 300; ++i)
        {
            const double f = 20.0 * std::pow (1000.0, i / 300.0);
            double db = 0.0;
            for (int j = 0; j < k; ++j) db += 2.0 * hp[(size_t) j].magnitudeDb (f, fsv);
            if (k < numBands - 1) db += 2.0 * lp[(size_t) k].magnitudeDb (f, fsv);
            const auto pt = Point<float> (fx (f), dy (db));
            if (i == 0) pa.startNewSubPath (pt); else pa.lineTo (pt);
        }
        g.setColour (bandCol[k]); g.strokePath (pa, PathStrokeType (2.0f));
    }
}

MultibandLimiterEditor::MultibandLimiterEditor (MultibandLimiterProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);
    content.addAndMakeVisible (visual);
    content.addAndMakeVisible (assist);
    content.addAndMakeVisible (curve);
    const char* bn[] = { "LOW", "LO-MID", "HI-MID", "HIGH" };
    const Colour bc[] = { xazaui::onPanel (harmEven), xazaui::green, xazaui::onPanel (harmOdd), xazaui::serC };
    for (int k = 0; k < numBands; ++k)
    {
        const String n (k + 1);
        setupKnob (bandThr[(size_t) k], (String (bn[k]) + " THR").toRawUTF8(), "Peak threshold of this band: its samples are held at or below this level (2 ms lookahead).", "t" + n, bc[k]);
        setupKnob (bandRel[(size_t) k], (String (bn[k]) + " REL").toRawUTF8(), "Release of this band's limiter. Longer = less distortion on low notes, more pumping.", "r" + n, bc[k]);
    }
    setupKnob (input, "INPUT", "Gain before the band split (0-24 dB).", "input", xazaui::dim);
    const char* xn[] = { "XO 1", "XO 2", "XO 3" };
    for (int j = 0; j < 3; ++j) setupKnob (xo[(size_t) j], xn[j], "Crossover between neighbouring bands (LR4; the bands sum back to an allpass).", "x" + String (j + 1), xazaui::dim);
    setupKnob (ceiling, "CEILING", "Output ceiling of the final full-band limiter (sample peak; every sample stays at or below it).", "ceiling", xazaui::green);
    setupKnob (finalRel, "FINAL REL", "Release of the final limiter.", "frel", xazaui::green);
    setupKnob (link, "LINK", "Stereo link of every limiter: 100 % = same gain on both channels.", "link", xazaui::green);
    int id = 1;
    for (const auto& fp : MultibandLimiterProcessor::factoryPresets()) presets.addItem (fp.name, id++);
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

MultibandLimiterEditor::~MultibandLimiterEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void MultibandLimiterEditor::setupKnob (Knob& k, const char* name, const char* tip, const String& paramId, Colour c)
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

void MultibandLimiterEditor::resized()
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
    harmArea = strip.removeFromLeft ((strip.getWidth() - 10) * 64 / 100); strip.removeFromLeft (10);
    shapeArea = strip;
    auto place = [] (Knob& k, Rectangle<int> r) { r = r.reduced (3, 0); k.label.setBounds (r.removeFromTop (14)); k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, juce::jmin (74, r.getWidth()), 18); k.slider.setBounds (r); };
    {
        auto a = harmArea.reduced (6, 6); a.removeFromTop (18);
        const int w = a.getWidth() / 8;
        for (int k = 0; k < numBands; ++k) { place (bandThr[(size_t) k], a.removeFromLeft (w)); place (bandRel[(size_t) k], a.removeFromLeft (w)); }
        auto b = shapeArea.reduced (6, 6); b.removeFromTop (18);
        const int v = b.getWidth() / 4;
        place (input, b.removeFromLeft (v));
        for (int j = 0; j < 2; ++j) place (xo[(size_t) j], b.removeFromLeft (v));
        place (xo[2], b);
    }
    auto s = sideArea.reduced (10, 8);
    s.removeFromTop (18);
    {
        auto row = s.removeFromTop (96);
        place (ceiling, row.removeFromLeft (row.getWidth() / 2)); place (finalRel, row);
        s.removeFromTop (6);
        place (link, s.removeFromTop (96).reduced (30, 0));
    }
    visual.place (content, Rectangle<int> (0, 56, designW, designH - 56).reduced (16, 10), { &harmArea, &shapeArea, &sideArea });
    assist.place (16, fullH - assist.height, fullW - 32);
}

void MultibandLimiterEditor::timerCallback()
{
    auto& m = proc.meters();
    auto fall = [] (float current, float v) { return v >= current ? v : jmax (v, current - 1.5f); };
    inPeak = fall (inPeak, m.inPeakDb.load());
    outPk = fall (outPk, m.outPeakDb.load());
    curve.repaint();
    repaint (sideArea.transformedBy (content.getTransform()));
}

void MultibandLimiterEditor::paint (Graphics& g)
{
    using namespace xazaui;
    g.addTransform (content.getTransform());
    lnf.paintFace (g, content, fullW, fullH);
    const std::pair<Rectangle<int>, const char*> groups[] = { { harmArea, "BANDS (THRESHOLD / RELEASE)" }, { shapeArea, "INPUT / CROSSOVERS" }, { sideArea, "FINAL LIMITER" } };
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
    
    g.setColour (dim); g.setFont (xazaui::uiFont (10.0f, Font::bold));
    g.drawText ("LATENCY  " + String (proc.latencySamples()) + " smp", s.removeFromTop (16), Justification::centredLeft);
}
