#include "PluginEditor.h"

using namespace juce;


namespace
{
using namespace xaza::mbc;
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

    // clip curve of each band (input and band drive applied, gain-compensated), input / output +-1.5
    const Colour bandCol[] = { harmEven, green, harmOdd };
    g.setColour (dim); g.setFont (xazaui::uiFont (11.0f, Font::bold));
    g.drawText ("BAND CLIP CURVES (low / mid / high)", left.removeFromTop (16).toNearestInt(), Justification::centredLeft);
    auto sq = left.reduced (4.0f);
    const float side = std::min (sq.getWidth(), sq.getHeight());
    sq = sq.withSizeKeepingCentre (side, side);
    xazaui::screenFill (g, sq);
    g.setColour (panelEdge); g.drawRect (sq); g.drawLine (sq.getCentreX(), sq.getY(), sq.getCentreX(), sq.getBottom()); g.drawLine (sq.getX(), sq.getCentreY(), sq.getRight(), sq.getCentreY());
    auto map = [&] (double x, double y) { return Point<float> (sq.getCentreX() + (float) (x / 1.5) * side * 0.5f, sq.getCentreY() - (float) (jlimit (-1.5, 1.5, y) / 1.5) * side * 0.5f); };
    g.setColour (dim.withAlpha (0.5f)); g.drawLine (Line<float> (map (-1.5, -1.5), map (1.5, 1.5)), 1.0f);
    for (int k = numBands - 1; k >= 0; --k)
    {
        Path pa;
        for (int i = 0; i <= 240; ++i)
        {
            const double x = -1.5 + 3.0 * i / 240.0, y = bandTransfer (p, k, x);
            if (i == 0) pa.startNewSubPath (map (x, y)); else pa.lineTo (map (x, y));
        }
        g.setColour (bandCol[k]); g.strokePath (pa, PathStrokeType (k == 1 ? 2.0f : 1.6f));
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
    const auto lp1 = designBiquad (FilterType::LowPass, fsv, p.xoLowHz, 0.7071067811865476), hp1 = designBiquad (FilterType::HighPass, fsv, p.xoLowHz, 0.7071067811865476);
    const auto lp2 = designBiquad (FilterType::LowPass, fsv, p.xoHighHz, 0.7071067811865476), hp2 = designBiquad (FilterType::HighPass, fsv, p.xoHighHz, 0.7071067811865476);
    for (int k = 0; k < numBands; ++k)
    {
        Path pa;
        for (int i = 0; i <= 300; ++i)
        {
            const double f = 20.0 * std::pow (1000.0, i / 300.0);
            const double db = k == 0 ? 2.0 * lp1.magnitudeDb (f, fsv)
                            : k == 1 ? 2.0 * (hp1.magnitudeDb (f, fsv) + lp2.magnitudeDb (f, fsv))
                                     : 2.0 * (hp1.magnitudeDb (f, fsv) + hp2.magnitudeDb (f, fsv));
            const auto pt = Point<float> (fx (f), dy (db));
            if (i == 0) pa.startNewSubPath (pt); else pa.lineTo (pt);
        }
        g.setColour (bandCol[k]); g.strokePath (pa, PathStrokeType (2.0f));
    }
}

MultibandClipEditor::MultibandClipEditor (MultibandClipProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);
    content.addAndMakeVisible (visual);
    content.addAndMakeVisible (assist);
    content.addAndMakeVisible (curve);
    const char* bn[] = { "LOW", "MID", "HIGH" };
    const Colour bc[] = { xazaui::onPanel (harmEven), xazaui::green, xazaui::onPanel (harmOdd) };
    for (int k = 0; k < numBands; ++k)
    {
        const String n (k + 1);
        setupKnob (bandDrive[(size_t) k], (String (bn[k]) + " DRV").toRawUTF8(), "Drive into this band's clipper; the band is scaled back after it, so unclipped material keeps its level.", "d" + n, bc[k]);
        setupKnob (bandCeil[(size_t) k], (String (bn[k]) + " CEIL").toRawUTF8(), "Clip level of this band (relative to full scale).", "c" + n, bc[k]);
    }
    setupKnob (knee, "KNEE", "Shared knee: 0 % = hard clip, 100 % = the curve bends from half the ceiling.", "knee", xazaui::dim);
    setupKnob (input, "INPUT", "Gain before the band split (0-18 dB).", "input", xazaui::dim);
    setupKnob (xoLow, "XO LOW", "Low / mid crossover (LR4).", "xoLow", xazaui::dim);
    setupKnob (xoHigh, "XO HIGH", "Mid / high crossover (LR4).", "xoHigh", xazaui::dim);
    setupKnob (output, "OUTPUT", "Output gain.", "output", xazaui::green);
    setupKnob (finalCeiling, "FINAL CEIL", "Ceiling of the final full-band clipper after the bands are summed.", "finalCeiling", xazaui::green);
    finalClip.addItemList ({ "Final Off", "Final On" }, 1);
    finalClip.setTooltip ("Full-band knee clip after the band sum. It catches peaks the bands build up together, at the cost of more aliasing on loud highs.");
    finalAtt = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (proc.state, "final", finalClip);
    content.addAndMakeVisible (finalClip);
    int id = 1;
    for (const auto& fp : MultibandClipProcessor::factoryPresets()) presets.addItem (fp.name, id++);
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

MultibandClipEditor::~MultibandClipEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void MultibandClipEditor::setupKnob (Knob& k, const char* name, const char* tip, const String& paramId, Colour c)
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

void MultibandClipEditor::resized()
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
    harmArea = strip.removeFromLeft ((strip.getWidth() - 10) * 60 / 100); strip.removeFromLeft (10);
    shapeArea = strip;
    auto place = [] (Knob& k, Rectangle<int> r) { r = r.reduced (3, 0); k.label.setBounds (r.removeFromTop (14)); k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, juce::jmin (74, r.getWidth()), 18); k.slider.setBounds (r); };
    {
        auto a = harmArea.reduced (6, 6); a.removeFromTop (18);
        const int w = a.getWidth() / 7;
        for (int k = 0; k < numBands; ++k) { place (bandDrive[(size_t) k], a.removeFromLeft (w)); place (bandCeil[(size_t) k], a.removeFromLeft (w)); }
        place (knee, a);
        auto b = shapeArea.reduced (6, 6); b.removeFromTop (18);
        const int v = b.getWidth() / 4;
        place (input, b.removeFromLeft (v)); place (xoLow, b.removeFromLeft (v)); place (xoHigh, b.removeFromLeft (v)); place (output, b);
    }
    auto s = sideArea.reduced (10, 8);
    s.removeFromTop (18);
    finalClip.setBounds (s.removeFromTop (26)); s.removeFromTop (6);
    place (finalCeiling, s.removeFromTop (100).reduced (16, 0));
    visual.place (content, Rectangle<int> (0, 56, designW, designH - 56).reduced (16, 10), { &harmArea, &shapeArea, &sideArea });
    assist.place (16, fullH - assist.height, fullW - 32);
}

void MultibandClipEditor::timerCallback()
{
    auto& m = proc.meters();
    auto fall = [] (float current, float v) { return v >= current ? v : jmax (v, current - 1.5f); };
    inPeak = fall (inPeak, m.inPeakDb.load());
    outPk = fall (outPk, m.outPeakDb.load());
    colPk = fall (colPk, m.colourDb.load());
    curve.repaint();
    repaint (sideArea.transformedBy (content.getTransform()));
}

void MultibandClipEditor::paint (Graphics& g)
{
    using namespace xazaui;
    g.addTransform (content.getTransform());
    lnf.paintFace (g, content, fullW, fullH);
    const std::pair<Rectangle<int>, const char*> groups[] = { { harmArea, "BANDS (DRIVE / CEILING)" }, { shapeArea, "INPUT / CROSSOVERS / OUTPUT" }, { sideArea, "FINAL CLIP" } };
    int i = 0;
    for (const auto& [a, name] : groups)
    {
        panelBox (g, a, name, i);
        ++i;
    }
    auto s = sideArea.reduced (10, 8);
    s.setY (finalCeiling.slider.getBottom() + 14);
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
