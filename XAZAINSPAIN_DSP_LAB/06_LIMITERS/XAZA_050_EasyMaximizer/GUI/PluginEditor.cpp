#include "PluginEditor.h"

using namespace juce;


namespace
{
using namespace xaza::emx;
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

    // live gain reduction of the limiter and of the de-esser
    const Colour c1 = harmEven, c2 = harmOdd;
    auto& m = proc.meters();
    g.setColour (dim); g.setFont (xazaui::uiFont (11.0f, Font::bold));
    g.drawText ("GAIN REDUCTION (dB)   limiter / de-ess", left.removeFromTop (16).toNearestInt(), Justification::centredLeft);
    auto meter = left.reduced (4.0f).withTrimmedBottom (16.0f).withTrimmedLeft (24.0f);
    xazaui::screenFill (g, meter);
    auto gy = [&] (double db) { return jmap ((float) jlimit (-12.0, 0.0, db), 0.0f, -12.0f, meter.getY(), meter.getBottom()); };
    g.setFont (xazaui::uiFont (10.0f));
    for (double db : { 0.0, -3.0, -6.0, -9.0, -12.0 })
    {
        g.setColour (panelEdge); g.drawHorizontalLine ((int) gy (db), meter.getX(), meter.getRight());
        g.setColour (dim.withAlpha (0.7f)); g.drawText (String ((int) db), (int) meter.getX() - 26, (int) gy (db) - 6, 22, 12, Justification::centredRight);
    }
    const double vals[] = { (double) m.grDb.load(), (double) m.deessDb.load() };
    const char* names[] = { "LIMIT", "DE-ESS" };
    const float slot = meter.getWidth() / 2.0f;
    for (int k = 0; k < 2; ++k)
    {
        const float y0 = gy (0.0), y1 = gy (vals[k]);
        auto r = Rectangle<float> (meter.getX() + slot * k + slot * 0.3f, jmin (y0, y1), slot * 0.4f, std::abs (y1 - y0));
        g.setColour ((k == 0 ? c2 : c1).withAlpha (0.85f)); g.fillRect (r);
        g.setColour (dim); g.drawText (String (names[k]) + "  " + String (vals[k], 1), (int) (meter.getX() + slot * k), (int) meter.getBottom() + 2, (int) slot, 12, Justification::centred);
    }

    // history (10 s): short-term loudness and gain reduction
    g.setColour (dim); g.setFont (xazaui::uiFont (11.0f, Font::bold));
    xazaui::keyText (g, "SHORT-TERM LOUDNESS (10 s)   *output*   *GR* (dB, lower scale)", area.removeFromTop (16), Justification::centredLeft, { c1, c2 });
    auto plot = area.reduced (34.0f, 4.0f).withTrimmedBottom (14.0f);
    xazaui::screenFill (g, plot);
    auto ly = [&] (double lufs) { return jmap ((float) jlimit (-30.0, 0.0, lufs), 0.0f, -30.0f, plot.getY(), plot.getBottom()); };
    g.setFont (xazaui::uiFont (10.0f));
    for (double l : { 0.0, -6.0, -12.0, -18.0, -24.0, -30.0 })
    {
        g.setColour (panelEdge); g.drawHorizontalLine ((int) ly (l), plot.getX(), plot.getRight());
        g.setColour (dim.withAlpha (0.7f)); g.drawText (String ((int) l), (int) plot.getX() - 32, (int) ly (l) - 6, 28, 12, Justification::centredRight);
    }
    for (int k = 0; k < 2; ++k)
    {
        const auto& h = k == 0 ? h1 : h2;
        Path pa; bool started = false;
        for (int i = 0; i < histLen; ++i)
        {
            const float x = plot.getX() + plot.getWidth() * (float) i / (float) (histLen - 1);
            const float v = h[(size_t) ((pos + i) % histLen)];
            float y;
            if (k == 0) y = jmap (jlimit (0.0f, 12.0f, -v), 0.0f, 12.0f, plot.getBottom() - plot.getHeight() * 0.25f, plot.getBottom());
            else { if (v <= -60.0f) { started = false; continue; } y = ly (v); }
            if (! started) { pa.startNewSubPath (x, y); started = true; } else pa.lineTo (x, y);
        }
        g.setColour (k == 0 ? c2 : c1); g.strokePath (pa, PathStrokeType (1.6f));
    }
    g.setColour (dim); g.drawText ("-10 s", (int) plot.getX(), (int) plot.getBottom() + 2, 40, 12, Justification::centredLeft);
    g.drawText ("now", (int) plot.getRight() - 40, (int) plot.getBottom() + 2, 40, 12, Justification::centredRight);
    ignoreUnused (p);
}

EasyMaximizerEditor::EasyMaximizerEditor (EasyMaximizerProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);
    content.addAndMakeVisible (visual);
    content.addAndMakeVisible (assist);
    content.addAndMakeVisible (curve);
    setupKnob (loudness, "LOUDNESS", "How much louder: 0-100 % = 0-15 dB into the limiter. With Wide, also up to +3 dB of side.", "loudness", xazaui::onPanel (harmEven));
    setupKnob (ceiling, "CEILING", "Output ceiling: every sample stays at or below it (sample peak; use 045 for true peak).", "ceiling", xazaui::green);
    style.addItemList ({ "Transparent", "Loud", "Punch", "Wide", "De-ess" }, 1);
    style.setTooltip ("Transparent: slow release. Loud: fast release. Punch: short lookahead (attacks pass). Wide: more side as Loudness rises. De-ess: highs above 5 kHz kept no louder than the rest.");
    styleAtt = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (proc.state, "style", style);
    content.addAndMakeVisible (style);
    styleLabel.setText ("STYLE", dontSendNotification); styleLabel.setJustificationType (Justification::centred);
    styleLabel.setFont (xazaui::uiFont (11.0f, Font::bold)); content.addAndMakeVisible (styleLabel);
    delta.setTooltip ("Listen to what the maximizer removes.");
    deltaAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.state, "delta", delta);
    content.addAndMakeVisible (delta);
    int id = 1;
    for (const auto& fp : EasyMaximizerProcessor::factoryPresets()) presets.addItem (fp.name, id++);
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

EasyMaximizerEditor::~EasyMaximizerEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void EasyMaximizerEditor::setupKnob (Knob& k, const char* name, const char* tip, const String& paramId, Colour c)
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

void EasyMaximizerEditor::resized()
{
    content.setBounds (0, 0, fullW, fullH);
    assist.setBounds ({});   // not part of the arrangement
    content.setTransform (AffineTransform::scale ((float) getWidth() / fullW, (float) getHeight() / fullH));
    auto header = Rectangle<int> (0, 0, designW, 56).reduced (16, 12);
    presets.setBounds (header.removeFromRight (220));
    auto body = Rectangle<int> (0, 56, designW, designH - 56).reduced (16, 10);
    sideArea = body.removeFromRight (200);
    body.removeFromRight (12);
    harmArea = body.removeFromLeft (330); body.removeFromLeft (12);   // one gesture: the loudness knob takes the whole height
    shapeArea = body.removeFromBottom (104);
    body.removeFromBottom (8);
    curve.setBounds (body);
    auto place = [] (Knob& k, Rectangle<int> r) { r = r.reduced (3, 0); k.label.setBounds (r.removeFromTop (14)); k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, juce::jmin (74, r.getWidth()), 18); k.slider.setBounds (r); };
    {
        auto a = harmArea.reduced (6, 6); a.removeFromTop (18);
        place (loudness, a.withSizeKeepingCentre (a.getWidth(), juce::jmin (a.getHeight(), a.getWidth() + 32)));
        auto b = shapeArea.reduced (6, 6); b.removeFromTop (18);
        auto sc = b.removeFromLeft (b.getWidth() / 2).reduced (10, 0);
        styleLabel.setBounds (sc.removeFromTop (14)); sc.removeFromTop (8); style.setBounds (sc.removeFromTop (28));
        auto d = b.reduced (10, 0); d.removeFromTop (22); delta.setBounds (d.removeFromTop (28));
    }
    auto s = sideArea.reduced (10, 8);
    s.removeFromTop (18);
    {
        auto row = s.removeFromTop (96);
        place (ceiling, row.withSizeKeepingCentre (row.getWidth() / 2, row.getHeight()));
    }
    visual.place (content, Rectangle<int> (0, 56, designW, designH - 56).reduced (16, 10), { &harmArea, &shapeArea, &sideArea });
    assist.place (16, fullH - assist.height, fullW - 32);
}

void EasyMaximizerEditor::timerCallback()
{
    auto& m = proc.meters();
    auto fall = [] (float current, float v) { return v >= current ? v : jmax (v, current - 1.5f); };
    inPeak = fall (inPeak, m.inPeakDb.load());
    outPk = fall (outPk, m.outPeakDb.load());
    curve.push (m.grDb.load(), m.shortTermLufs.load());
    curve.repaint();
    repaint (sideArea.transformedBy (content.getTransform()));
}

void EasyMaximizerEditor::paint (Graphics& g)
{
    using namespace xazaui;
    g.addTransform (content.getTransform());
    lnf.paintFace (g, content, fullW, fullH);
    const std::pair<Rectangle<int>, const char*> groups[] = { { harmArea, "LOUDNESS" }, { shapeArea, "STYLE / MONITOR" }, { sideArea, "OUTPUT" } };
    int i = 0;
    for (const auto& [a, name] : groups)
    {
        panelBox (g, a, name, i);
        ++i;
    }
    auto s = sideArea.reduced (10, 8);
    s.setY (ceiling.slider.getBottom() + 12);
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
