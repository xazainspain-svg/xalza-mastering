#include "PluginEditor.h"

using namespace juce;


namespace
{
using namespace xaza::bde;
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

    // mode curve (drive applied), input / output +-1.5
    g.setColour (dim); g.setFont (xazaui::uiFont (11.0f, Font::bold));
    g.drawText ("MODE CURVE (drive applied)", left.removeFromTop (16).toNearestInt(), Justification::centredLeft);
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

    // small-signal response (exact formula of the engine) with the band centres
    g.setColour (dim); g.setFont (xazaui::uiFont (11.0f, Font::bold));
    g.drawText ("SMALL-SIGNAL RESPONSE (dB, mix 100 %) + BAND CENTRES", area.removeFromTop (16).toNearestInt(), Justification::centredLeft);
    auto plot = area.reduced (34.0f, 4.0f).withTrimmedBottom (14.0f);
    xazaui::screenFill (g, plot);
    const double fsv = proc.getSampleRate() > 0 ? proc.getSampleRate() : 48000.0;
    auto fx = [&] (double f) { return plot.getX() + plot.getWidth() * (float) (std::log (f / 20.0) / std::log (1000.0)); };
    auto dy = [&] (double db) { return jmap ((float) jlimit (-9.0, 15.0, db), -9.0f, 15.0f, plot.getBottom(), plot.getY()); };
    g.setFont (xazaui::uiFont (10.0f));
    for (double db : { -6.0, 0.0, 6.0, 12.0 })
    {
        g.setColour (exactlyEqual (db, 0.0) ? dim.withAlpha (0.6f) : panelEdge); g.drawHorizontalLine ((int) dy (db), plot.getX(), plot.getRight());
        g.setColour (dim.withAlpha (0.7f)); g.drawText (String ((int) db), (int) plot.getX() - 32, (int) dy (db) - 6, 28, 12, Justification::centredRight);
    }
    for (double f : { 100.0, 1000.0, 10000.0 })
    {
        g.setColour (panelEdge); g.drawVerticalLine ((int) fx (f), plot.getY(), plot.getBottom());
        g.setColour (dim); g.drawText (f >= 1000.0 ? String ((int) (f / 1000.0)) + "k" : String ((int) f), (int) fx (f) - 20, (int) plot.getBottom() + 2, 40, 12, Justification::centred);
    }
    Path resp;
    for (int i = 0; i <= 300; ++i)
    {
        const double f = 20.0 * std::pow (1000.0, i / 300.0);
        const auto pt = Point<float> (fx (f), dy (f < 0.5 * fsv ? smallSignalDb (p, fsv, f) : 0.0));
        if (i == 0) resp.startNewSubPath (pt); else resp.lineTo (pt);
    }
    xazaui::strokeTrace (g, resp, green, 2.0f);
    for (int k = 0; k < numBands; ++k)
    {
        const float x = fx (p.freqHz[(size_t) k]), y = dy (p.gainDb[(size_t) k]);
        g.setColour (harmEven); g.fillEllipse (x - 5.0f, y - 5.0f, 10.0f, 10.0f);
        g.setColour (background); g.setFont (xazaui::uiFont (9.0f, Font::bold)); g.drawText (String (k + 1), (int) x - 5, (int) y - 5, 10, 10, Justification::centred);
    }
}

BandEnhancerEditor::BandEnhancerEditor (BandEnhancerProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);
    content.addAndMakeVisible (visual);
    content.addAndMakeVisible (assist);
    content.addAndMakeVisible (curve);
    for (int k = 0; k < numBands; ++k)
    {
        const String n (k + 1);
        setupKnob (freq[(size_t) k], ("FREQ " + n).toRawUTF8(), "Centre of the band whose content is saturated and added back.", "f" + n, xazaui::dim);
        setupKnob (amount[(size_t) k], ("AMT " + n).toRawUTF8(), "Gain of the saturated band added to the signal (0 dB = band off; negative values pull the band down).", "g" + n, xazaui::onPanel (harmEven));
    }
    setupKnob (width, "WIDTH", "Q of every band (band-pass, 12 dB/oct skirts).", "width", xazaui::dim);
    setupKnob (drive, "DRIVE", "Drive into the band saturators (0-24 dB). The small-signal level does not change.", "drive", xazaui::onPanel (harmEven));
    setupKnob (mix, "MIX", "Amount of the enhanced signal against the untouched (latency-aligned) input.", "mix", xazaui::onPanel (harmOdd));
    setupKnob (output, "OUTPUT", "Output gain.", "output", xazaui::green);
    mode.addItemList ({ "Clean", "Soft", "Warm", "Rectify" }, 1);
    mode.setTooltip ("Clean: linear (parallel EQ). Soft: odd harmonics. Warm: asymmetric (even + odd). Rectify: strong even harmonics.");
    modeAtt = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (proc.state, "mode", mode);
    content.addAndMakeVisible (mode);
    int id = 1;
    for (const auto& fp : BandEnhancerProcessor::factoryPresets()) presets.addItem (fp.name, id++);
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

BandEnhancerEditor::~BandEnhancerEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void BandEnhancerEditor::setupKnob (Knob& k, const char* name, const char* tip, const String& paramId, Colour c)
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

void BandEnhancerEditor::resized()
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
        const int w = a.getWidth() / numBands;
        for (int k = 0; k < numBands; ++k)
        {
            auto col = a.removeFromLeft (w);
            place (freq[(size_t) k], col.removeFromLeft (col.getWidth() / 2)); place (amount[(size_t) k], col);
        }
        auto b = shapeArea.reduced (6, 6); b.removeFromTop (18);
        const int v = b.getWidth() / 4;
        place (width, b.removeFromLeft (v)); place (drive, b.removeFromLeft (v));
        mode.setBounds (b.removeFromLeft (v).reduced (4, 0).withSizeKeepingCentre (v - 8, 26));
        place (mix, b);
    }
    auto s = sideArea.reduced (10, 8);
    s.removeFromTop (18);
    place (output, s.removeFromTop (100).reduced (16, 0));
    visual.place (content, Rectangle<int> (0, 56, designW, designH - 56).reduced (16, 10), { &harmArea, &shapeArea, &sideArea });
    assist.place (16, fullH - assist.height, fullW - 32);
}

void BandEnhancerEditor::timerCallback()
{
    auto& m = proc.meters();
    auto fall = [] (float current, float v) { return v >= current ? v : jmax (v, current - 1.5f); };
    inPeak = fall (inPeak, m.inPeakDb.load());
    outPk = fall (outPk, m.outPeakDb.load());
    colPk = fall (colPk, m.colourDb.load());
    curve.repaint();
    repaint (sideArea.transformedBy (content.getTransform()));
}

void BandEnhancerEditor::paint (Graphics& g)
{
    using namespace xazaui;
    g.addTransform (content.getTransform());
    lnf.paintFace (g, content, fullW, fullH);
    const std::pair<Rectangle<int>, const char*> groups[] = { { harmArea, "BANDS (FREQ / AMOUNT)" }, { shapeArea, "CHARACTER" }, { sideArea, "OUTPUT" } };
    int i = 0;
    for (const auto& [a, name] : groups)
    {
        panelBox (g, a, name, i);
        ++i;
    }
    auto s = sideArea.reduced (10, 8);
    s.setY (output.slider.getBottom() + 14);
    auto line = [&] (const String& name, float value)
    {
        auto r = s.removeFromTop (32);
        g.setColour (dim); g.setFont (xazaui::uiFont (10.0f, Font::bold)); g.drawText (name, r.removeFromTop (13), Justification::centredLeft);
        g.setColour (value > -0.1f ? red : text); g.setFont (xazaui::uiFont (14.0f, Font::bold));
        g.drawText (value <= -119.0f ? String ("-inf") : String (value, 1) + " dBFS", r, Justification::centredLeft);
    };
    line ("IN PEAK", inPeak);
    line ("OUT PEAK", outPk);
    line ("ENHANCE PEAK", colPk);
    g.setColour (dim); g.setFont (xazaui::uiFont (10.0f, Font::bold));
    g.drawText ("LATENCY  " + String (proc.latencySamples()) + " smp", s.removeFromTop (16), Justification::centredLeft);
}
