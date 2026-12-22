#include "PluginEditor.h"

using namespace juce;


namespace
{
using namespace xaza::hgn;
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
    auto bars = area.removeFromLeft (area.getWidth() * 0.58f);
    area.removeFromLeft (16.0f);

    // harmonic bars: exact levels for a sine at the reference (drive), with mix
    g.setColour (dim); g.setFont (xazaui::uiFont (11.0f, Font::bold));
    g.drawText ("HARMONICS AT REFERENCE " + String (-p.driveDb, 1) + " dBFS (dBc)", bars.removeFromTop (16).toNearestInt(), Justification::centredLeft);
    auto plot = bars.reduced (34.0f, 4.0f).withTrimmedBottom (14.0f);
    auto dbToY = [&] (double db) { return jmap ((float) jlimit (-96.0, 0.0, db), -96.0f, 0.0f, plot.getBottom(), plot.getY()); };
    g.setFont (xazaui::uiFont (10.0f));
    for (double db = 0.0; db >= -96.0; db -= 12.0)
    {
        const float y = dbToY (db);
        g.setColour (panelEdge); g.drawHorizontalLine ((int) y, plot.getX(), plot.getRight());
        g.setColour (dim.withAlpha (0.7f)); g.drawText (String ((int) db), (int) plot.getX() - 32, (int) y - 6, 28, 12, Justification::centredRight);
    }
    const auto pred = predictHarmonicsDb (p.levelDb);
    const double mixDb = gainToDb (std::max (p.mix, 1.0e-6));
    const float slot = plot.getWidth() / numHarmonics;
    for (int h = 0; h < numHarmonics; ++h)
    {
        const double v = pred[(size_t) h] + mixDb;
        const auto col = (h % 2 == 0) ? harmEven : harmOdd;
        auto r = Rectangle<float> (plot.getX() + slot * (float) h + slot * 0.22f, dbToY (v), slot * 0.56f, plot.getBottom() - dbToY (v));
        g.setColour (col.withAlpha (0.85f)); g.fillRect (r);
        g.setColour (text); g.drawText (v < -95.0 ? String ("off") : String (v, 1), (int) r.getX() - 10, (int) r.getY() - 15, (int) r.getWidth() + 20, 13, Justification::centred);
        g.setColour (dim); g.drawText ("H" + String (h + 2), (int) (plot.getX() + slot * (float) h), (int) plot.getBottom() + 2, (int) slot, 12, Justification::centred);
    }

    // transfer: output vs input over +-1.25 x reference (dry + generator, mix applied)
    g.setColour (dim); g.setFont (xazaui::uiFont (11.0f, Font::bold));
    g.drawText ("TRANSFER (x reference)", area.removeFromTop (16).toNearestInt(), Justification::centredLeft);
    auto sq = area.reduced (6.0f);
    const float side = std::min (sq.getWidth(), sq.getHeight());
    sq = sq.withSizeKeepingCentre (side, side);
    xazaui::screenFill (g, sq);
    g.setColour (panelEdge); g.drawRect (sq); g.drawLine (sq.getCentreX(), sq.getY(), sq.getCentreX(), sq.getBottom()); g.drawLine (sq.getX(), sq.getCentreY(), sq.getRight(), sq.getCentreY());
    const Poly poly = solvePoly (p.levelDb);
    auto map = [&] (double x, double y) { return Point<float> (sq.getCentreX() + (float) (x / 1.25) * side * 0.5f, sq.getCentreY() - (float) (y / 1.25) * side * 0.5f); };
    g.setColour (dim.withAlpha (0.5f)); g.drawLine (Line<float> (map (-1.25, -1.25), map (1.25, 1.25)), 1.0f);
    Path pa;
    for (int i = 0; i <= 200; ++i)
    {
        const double x = -1.25 + 2.5 * i / 200.0, y = x + p.mix * evalPoly (poly, std::clamp (x, -1.0, 1.0));
        if (i == 0) pa.startNewSubPath (map (x, y)); else pa.lineTo (map (x, y));
    }
    xazaui::strokeTrace (g, pa, green, 2.0f);
}

HarmonicGeneratorEditor::HarmonicGeneratorEditor (HarmonicGeneratorProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);
    content.addAndMakeVisible (visual);
    content.addAndMakeVisible (assist);
    content.addAndMakeVisible (curve);
    setupKnob (drive, "DRIVE", "Sets the reference: a sine at -drive dBFS gets exactly the harmonic levels shown. Louder input stops growing above it; quieter input gets less distortion.", "drive", xazaui::green);
    const char* hn[] = { "H2", "H3", "H4", "H5" };
    const char* ht[] = { "2nd harmonic level at the reference (dBc). Even: in phase.", "3rd harmonic level at the reference (dBc). Odd: compressive.",
                         "4th harmonic level at the reference (dBc). Also adds to the 2nd.", "5th harmonic level at the reference (dBc). Also adds to the 3rd." };
    for (int h = 0; h < numHarmonics; ++h) setupKnob (harm[(size_t) h], hn[h], ht[h], "h" + String (h + 2), h % 2 == 0 ? xazaui::onPanel (harmEven) : xazaui::onPanel (harmOdd));
    setupKnob (focusLow, "FOCUS LOW", "High-pass on the generator input only: lower frequencies stay clean.", "focusLow", xazaui::dim);
    setupKnob (focusHigh, "FOCUS HIGH", "Low-pass on the generator input only.", "focusHigh", xazaui::dim);
    setupKnob (mix, "MIX", "Amount of the generated harmonics added to the dry signal.", "mix", xazaui::green);
    setupKnob (output, "OUTPUT", "Output gain.", "output", xazaui::green);
    route.addItemList ({ "Stereo", "Mid", "Side" }, 1);
    route.setTooltip ("Generate on both channels, on the Mid only or on the Side only.");
    routeAtt = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (proc.state, "route", route);
    content.addAndMakeVisible (route);
    int id = 1;
    for (const auto& fp : HarmonicGeneratorProcessor::factoryPresets()) presets.addItem (fp.name, id++);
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

HarmonicGeneratorEditor::~HarmonicGeneratorEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void HarmonicGeneratorEditor::setupKnob (Knob& k, const char* name, const char* tip, const String& paramId, Colour c)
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

void HarmonicGeneratorEditor::resized()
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
    const int unit = (strip.getWidth() - 10) / 9;
    harmArea = strip.removeFromLeft (unit * 5); strip.removeFromLeft (10);
    shapeArea = strip;
    auto place = [] (Knob& k, Rectangle<int> r) { r = r.reduced (4, 0); k.label.setBounds (r.removeFromTop (14)); k.slider.setBounds (r); };
    auto row = [&] (Rectangle<int> a, std::initializer_list<Knob*> ks)
    {
        a = a.reduced (6, 6); a.removeFromTop (18);
        const int w = a.getWidth() / (int) ks.size();
        for (auto* k : ks) place (*k, a.removeFromLeft (w));
    };
    row (harmArea, { &drive, &harm[0], &harm[1], &harm[2], &harm[3] });
    row (shapeArea, { &focusLow, &focusHigh, &mix });
    auto s = sideArea.reduced (10, 8);
    s.removeFromTop (18);
    place (output, s.removeFromTop (100).reduced (16, 0));
    s.removeFromTop (8);
    route.setBounds (s.removeFromTop (24).reduced (6, 0));
    visual.place (content, Rectangle<int> (0, 56, designW, designH - 56).reduced (16, 10), { &harmArea, &shapeArea, &sideArea });
    assist.place (16, fullH - assist.height, fullW - 32);
}

void HarmonicGeneratorEditor::timerCallback()
{
    auto& m = proc.meters();
    auto fall = [] (float current, float v) { return v >= current ? v : jmax (v, current - 1.5f); };
    inPeak = fall (inPeak, m.inPeakDb.load());
    outPk = fall (outPk, m.outPeakDb.load());
    genPk = fall (genPk, m.genPeakDb.load());
    curve.repaint();
    repaint (sideArea.transformedBy (content.getTransform()));
}

void HarmonicGeneratorEditor::paint (Graphics& g)
{
    using namespace xazaui;
    g.addTransform (content.getTransform());
    lnf.paintFace (g, content, fullW, fullH);
    const std::pair<Rectangle<int>, const char*> groups[] = { { harmArea, "HARMONICS" }, { shapeArea, "FOCUS / MIX" }, { sideArea, "OUTPUT" } };
    int i = 0;
    for (const auto& [a, name] : groups)
    {
        panelBox (g, a, name, i);
        ++i;
    }
    auto s = sideArea.reduced (10, 8);
    s.setY (route.getBottom() + 10);
    auto line = [&] (const String& name, float value)
    {
        auto r = s.removeFromTop (32);
        g.setColour (dim); g.setFont (xazaui::uiFont (10.0f, Font::bold)); g.drawText (name, r.removeFromTop (13), Justification::centredLeft);
        g.setColour (value > -0.1f ? red : text); g.setFont (xazaui::uiFont (14.0f, Font::bold));
        g.drawText (value <= -119.0f ? String ("-inf") : String (value, 1) + " dBFS", r, Justification::centredLeft);
    };
    line ("IN PEAK", inPeak);
    line ("OUT PEAK", outPk);
    line ("HARMONICS PEAK", genPk);
    g.setColour (dim); g.setFont (xazaui::uiFont (10.0f, Font::bold));
    g.drawText ("LATENCY  " + String (proc.latencySamples()) + " smp", s.removeFromTop (16), Justification::centredLeft);
}
