#include "PluginEditor.h"

using namespace juce;


namespace
{
using namespace xaza::tne;
const juce::Colour bandColours[numBands] = { xazaui::serA, xazaui::serD, xazaui::serB, xazaui::serC };
const char* bandNames[numBands] = { "LOW", "LOW MID", "HIGH MID", "HIGH" };
} // namespace

using namespace juce;

// ----------------------------------------------------------------------------------------- curve
float CurveView::freqToX (double f) const { const auto r = plot(); return r.getX() + r.getWidth() * (float) (std::log (f / fLo) / std::log (fHi / fLo)); }
double CurveView::xToFreq (float x) const { const auto r = plot(); return fLo * std::pow (fHi / fLo, jlimit (0.0, 1.0, (double) ((x - r.getX()) / r.getWidth()))); }
float CurveView::dbToY (double db) const { const auto r = plot(); return jmap ((float) jlimit (-dbRange, dbRange, db), (float) -dbRange, (float) dbRange, r.getBottom(), r.getY()); }
double CurveView::yToDb (float y) const { const auto r = plot(); return jlimit (-dbRange, dbRange, (double) jmap (y, r.getBottom(), r.getY(), (float) -dbRange, (float) dbRange)); }

int CurveView::hitBand (Point<float> pt) const
{
    const auto p = proc.readParams();
    int best = -1; float bestD = 16.0f;
    for (int b = 0; b < numBands; ++b)
    {
        const auto& d = p.bands[(size_t) b];
        if (! d.on) continue;
        const float dist = Point<float> (freqToX (d.freq), dbToY (d.gainDb)).getDistanceFrom (pt);
        if (dist < bestD) { bestD = dist; best = b; }
    }
    return best;
}

void CurveView::setParam (const String& id, float value)
{
    if (auto* p = proc.state.getParameter (id)) p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void CurveView::mouseDown (const MouseEvent& e)
{
    dragging = hitBand (e.position);
    if (dragging >= 0)
        for (auto* w : { "Freq", "Gain" }) if (auto* p = proc.state.getParameter (ToneEqProcessor::bandId (dragging, w))) p->beginChangeGesture();
}

void CurveView::mouseDrag (const MouseEvent& e)
{
    if (dragging < 0) return;
    setParam (ToneEqProcessor::bandId (dragging, "Freq"), (float) jlimit (bandMin[dragging], bandMax[dragging], xToFreq (e.position.x)));
    setParam (ToneEqProcessor::bandId (dragging, "Gain"), (float) yToDb (e.position.y));
}

void CurveView::mouseUp (const MouseEvent&)
{
    if (dragging >= 0)
        for (auto* w : { "Freq", "Gain" }) if (auto* p = proc.state.getParameter (ToneEqProcessor::bandId (dragging, w))) p->endChangeGesture();
    dragging = -1;
}

void CurveView::mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& w)
{
    const int b = hitBand (e.position);
    if (b < 0) return;
    const auto id = ToneEqProcessor::bandId (b, "Width");
    const float v = proc.state.getRawParameterValue (id)->load();
    setParam (id, jlimit (0.3f, 4.0f, v * std::pow (2.0f, -w.deltaY)));
}

void CurveView::paint (Graphics& g)
{
    using namespace xazaui;
    XAZA_SCREEN;
    const auto r = plot();
    screenBox (g, getLocalBounds().toFloat());
    const auto p = proc.readParams();
    const double fs = proc.sampleRateForUi();
    g.setFont (xazaui::uiFont (10.0f));
    for (double f : { 20.0, 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0, 20000.0 })
    {
        const float x = freqToX (f);
        g.setColour (panelEdge); g.drawVerticalLine ((int) x, r.getY(), r.getBottom());
        g.setColour (dim.withAlpha (0.7f));
        g.drawText (f >= 1000.0 ? String ((int) (f / 1000.0)) + "k" : String ((int) f), (int) x - 15, (int) r.getBottom() + 2, 30, 12, Justification::centred);
    }
    for (double db = -12.0; db <= 12.0; db += 3.0)
    {
        const float y = dbToY (db);
        g.setColour (std::abs (db) < 0.1 ? dim.withAlpha (0.5f) : panelEdge); g.drawHorizontalLine ((int) y, r.getX(), r.getRight());
        g.setColour (dim.withAlpha (0.7f)); g.drawText (String ((int) db), (int) r.getX() - 28, (int) y - 6, 24, 12, Justification::centredRight);
    }
    const double top = std::min (fHi, 0.499 * fs);
    auto pathFor = [&] (int path, int only)
    {
        Path pa; bool first = true;
        Params q = p;
        if (only >= 0) for (int b = 0; b < numBands; ++b) if (b != only) q.bands[(size_t) b].gainDb = 0.0;
        for (float x = r.getX(); x <= r.getRight(); x += 1.5f)
        {
            const double f = xToFreq (x);
            if (f > top) break;
            const auto pt = Point<float> (x, dbToY (curveDb (q, fs, f, only >= 0 ? (p.bands[(size_t) only].route == Route::Side ? 1 : 0) : path)));
            if (first) { pa.startNewSubPath (pt); first = false; } else pa.lineTo (pt);
        }
        return pa;
    };
    for (int b = 0; b < numBands; ++b)
        if (p.bands[(size_t) b].on && std::abs (p.bands[(size_t) b].gainDb) > 0.005)
        {
            g.setColour (bandColours[b].withAlpha (0.35f));
            g.strokePath (pathFor (0, b), PathStrokeType (1.0f));
        }
    bool routed = false;
    for (const auto& d : p.bands) routed = routed || (d.on && d.route != Route::Stereo && std::abs (d.gainDb) > 0.005);
    if (routed) { g.setColour (warn); g.strokePath (pathFor (1, -1), PathStrokeType (2.0f)); }
    xazaui::strokeTrace (g, pathFor (0, -1), green, 2.4f);
    for (int b = 0; b < numBands; ++b)
    {
        const auto& d = p.bands[(size_t) b];
        if (! d.on) continue;
        const auto c = Point<float> (freqToX (d.freq), dbToY (d.gainDb));
        g.setColour (bandColours[b]); g.fillEllipse (Rectangle<float> (16, 16).withCentre (c));
        g.setColour (background); g.setFont (xazaui::uiFont (10.0f, Font::bold));
        g.drawText (String (b + 1), Rectangle<float> (16, 16).withCentre (c), Justification::centred);
    }
    g.setColour (dim); g.setFont (xazaui::uiFont (10.0f));
    xazaui::keyText (g, routed ? "*mid*   *side*" : "drag nodes, wheel = width", r.reduced (6, 4), Justification::topRight, { green, warn });
}

// ----------------------------------------------------------------------------------------- editor
ToneEqEditor::ToneEqEditor (ToneEqProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);
    content.addAndMakeVisible (visual);
    content.addAndMakeVisible (assist);
    content.addAndMakeVisible (curve);
    for (int b = 0; b < numBands; ++b)
    {
        auto& c = cols[(size_t) b];
        setupKnob (c.gain, "GAIN", "Band gain (-12 to +12 dB).", ToneEqProcessor::bandId (b, "Gain"));
        setupKnob (c.freq, "FREQ", "Band frequency (inside this band's range).", ToneEqProcessor::bandId (b, "Freq"));
        setupKnob (c.width, "WIDTH", "Bell width in octaves (0.3 to 4).", ToneEqProcessor::bandId (b, "Width"));
        for (auto* k : { &c.gain, &c.freq, &c.width }) k->slider.setColour (Slider::rotarySliderFillColourId, xazaui::onPanel (bandColours[b]));
        c.style.addItemList (ToneEqProcessor::styleNames(), 1);
        c.route.addItemList (ToneEqProcessor::routeNames(), 1);
        c.style.setTooltip ("Clean: constant width, 12 dB/oct shelf. Broad: small boosts are wider, 6 dB/oct shelf. Contour: 12 dB/oct shelf with a small opposite bump.");
        c.route.setTooltip ("Stereo: both channels. Mid: centre. Side: difference.");
        c.on.setTooltip ("Band on / off.");
        c.onAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.state, ToneEqProcessor::bandId (b, "On"), c.on);
        c.styleAtt = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (proc.state, ToneEqProcessor::bandId (b, "Style"), c.style);
        c.routeAtt = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (proc.state, ToneEqProcessor::bandId (b, "Route"), c.route);
        content.addAndMakeVisible (c.on); content.addAndMakeVisible (c.style); content.addAndMakeVisible (c.route);
        if (b == 0 || b == numBands - 1)
        {
            c.shape.addItemList ({ "Bell", "Shelf" }, 1);
            c.shape.setTooltip ("Bell or shelf.");
            c.shapeAtt = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (proc.state, ToneEqProcessor::bandId (b, "Shape"), c.shape);
            content.addAndMakeVisible (c.shape);
        }
    }
    setupKnob (output, "OUTPUT", "Output gain (added to the auto gain).", "output");
    autoGain.setTooltip ("Keeps the level of pink noise unchanged by the curve, so you compare tone, not loudness.");
    autoGainAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.state, "autoGain", autoGain);
    content.addAndMakeVisible (autoGain);
    int id = 1;
    for (const auto& fp : ToneEqProcessor::factoryPresets()) presets.addItem (fp.name, id++);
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

ToneEqEditor::~ToneEqEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void ToneEqEditor::setupKnob (Knob& k, const char* name, const char* tip, const String& paramId)
{
    k.slider.setTextBoxStyle (Slider::TextBoxBelow, false, 74, 18);
    k.slider.setTooltip (tip);
    k.label.setText (name, dontSendNotification);
    k.label.setJustificationType (Justification::centred);
    k.label.setFont (xazaui::uiFont (11.0f, Font::bold));
    k.attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.state, paramId, k.slider);
    content.addAndMakeVisible (k.slider);
    content.addAndMakeVisible (k.label);
}

void ToneEqEditor::resized()
{
    content.setBounds (0, 0, fullW, fullH);
    assist.setBounds ({});   // not part of the arrangement
    content.setTransform (AffineTransform::scale ((float) getWidth() / fullW, (float) getHeight() / fullH));
    auto header = Rectangle<int> (0, 0, designW, 56).reduced (16, 12);
    presets.setBounds (header.removeFromRight (220));

    auto body = Rectangle<int> (0, 56, designW, designH - 56).reduced (16, 10);
    sideArea = body.removeFromRight (160);
    body.removeFromRight (12);
    auto strip = body.removeFromBottom (240);
    body.removeFromBottom (8);
    curve.setBounds (body);

    auto placeKnob = [] (Knob& k, Rectangle<int> r) { k.label.setBounds (r.removeFromTop (14)); k.slider.setBounds (r); };
    const int cw = (strip.getWidth() - 3 * 8) / numBands;
    for (int b = 0; b < numBands; ++b)
    {
        auto& c = cols[(size_t) b];
        c.area = strip.removeFromLeft (cw);
        strip.removeFromLeft (8);
        auto a = c.area.reduced (8, 6);
        auto head = a.removeFromTop (22);
        head.removeFromLeft (70);
        c.on.setBounds (head.removeFromRight (46));
        a.removeFromTop (4);
        placeKnob (c.gain, a.removeFromTop (80).withSizeKeepingCentre (84, 80));
        auto two = a.removeFromTop (62);
        placeKnob (c.freq, two.removeFromLeft (two.getWidth() / 2));
        placeKnob (c.width, two);
        a.removeFromTop (6);
        auto combos = a.removeFromTop (22);
        c.style.setBounds (combos.removeFromLeft ((combos.getWidth() - 4) / 2)); combos.removeFromLeft (4);
        c.route.setBounds (combos);
        a.removeFromTop (4);
        if (b == 0 || b == numBands - 1) c.shape.setBounds (a.removeFromTop (22));
    }

    auto s = sideArea.reduced (10, 8);
    s.removeFromTop (18);
    autoGain.setBounds (s.removeFromTop (30));
    s.removeFromTop (64);
    placeKnob (output, s.removeFromTop (96).reduced (20, 0));
    std::vector<Rectangle<int>*> blocks { &sideArea };
    for (auto& u : cols) { blocks.push_back (&u.area); }
    visual.place (content, Rectangle<int> (0, 56, designW, designH - 56).reduced (16, 10), blocks);
    assist.place (16, fullH - assist.height, fullW - 32);
}

void ToneEqEditor::timerCallback()
{
    auto& m = proc.meters();
    auto fall = [] (float current, float v) { return v >= current ? v : jmax (v, current - 1.5f); };
    inPeak = fall (inPeak, m.inPeakDb.load());
    outPk = fall (outPk, m.outPeakDb.load());
    for (int b = 0; b < numBands; ++b)
    {
        auto& c = cols[(size_t) b];
        const bool shelf = (b == 0 || b == numBands - 1) && proc.state.getRawParameterValue (ToneEqProcessor::bandId (b, "Shape"))->load() > 0.5f;
        c.width.slider.setEnabled (! shelf);
    }
    curve.repaint();
    repaint (sideArea.transformedBy (content.getTransform()));
}

void ToneEqEditor::paint (Graphics& g)
{
    using namespace xazaui;
    g.addTransform (content.getTransform());
    lnf.paintFace (g, content, fullW, fullH);

    for (int b = 0; b < numBands; ++b)
    {
        const auto a = cols[(size_t) b].area;
        panelBox (g, a);
        g.setColour (xazaui::onPanel (bandColours[b])); g.setFont (xazaui::uiFont (12.0f, Font::bold));
        g.drawText (bandNames[b], a.reduced (8, 6).removeFromTop (22), Justification::centredLeft);
    }
    panelBox (g, sideArea.toFloat());
    auto s = sideArea.reduced (10, 8);
    g.setColour (dim); g.setFont (xazaui::uiFont (10.0f, Font::bold));
    g.drawText ("LEVEL", s.removeFromTop (14), Justification::centredLeft);
    s.removeFromTop (4 + 30 + 4);
    const float ag = proc.meters().autoGainDb.load (std::memory_order_relaxed);
    const bool agOn = proc.state.getRawParameterValue ("autoGain")->load() > 0.5f;
    g.drawText ("AUTO GAIN", s.removeFromTop (13), Justification::centredLeft);
    g.setColour (agOn ? text : dim); g.setFont (xazaui::uiFont (15.0f, Font::bold));
    g.drawText (agOn ? (ag >= 0.005f ? "+" : "") + String (std::abs (ag) < 0.005f ? 0.0f : ag, 2) + " dB" : String ("off"), s.removeFromTop (22), Justification::centredLeft);
    s.setY (output.slider.getBottom() + 12);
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
    g.drawText ("LATENCY  0 smp", s.removeFromTop (16), Justification::centredLeft);
}
