#include "PluginEditor.h"

using namespace juce;

namespace xazaui
{
LookAndFeel::LookAndFeel()
{
    setColour (Slider::textBoxTextColourId, text);
    setColour (Slider::textBoxOutlineColourId, panelEdge);
    setColour (Slider::textBoxBackgroundColourId, background);
    setColour (Slider::textBoxHighlightColourId, greenDim);
    setColour (TextEditor::backgroundColourId, background);
    setColour (TextEditor::outlineColourId, panelEdge);
    setColour (TextEditor::focusedOutlineColourId, green);
    setColour (Label::textColourId, dim);
    setColour (ComboBox::backgroundColourId, panel);
    setColour (ComboBox::textColourId, text);
    setColour (ComboBox::outlineColourId, panelEdge);
    setColour (ComboBox::arrowColourId, green);
    setColour (PopupMenu::backgroundColourId, panel);
    setColour (PopupMenu::textColourId, text);
    setColour (PopupMenu::highlightedBackgroundColourId, greenDim);
    setColour (ToggleButton::textColourId, text);
}

void LookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float start, float end, Slider&)
{
    const auto bounds = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (6.0f);
    const float r = jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto c = bounds.getCentre();
    const float angle = start + pos * (end - start);
    Path track; track.addCentredArc (c.x, c.y, r - 3, r - 3, 0, start, end, true);
    g.setColour (panelEdge); g.strokePath (track, PathStrokeType (4.0f, PathStrokeType::curved, PathStrokeType::rounded));
    Path value; value.addCentredArc (c.x, c.y, r - 3, r - 3, 0, start, angle, true);
    g.setColour (green); g.strokePath (value, PathStrokeType (4.0f, PathStrokeType::curved, PathStrokeType::rounded));
    g.setColour (panel.brighter (0.08f)); g.fillEllipse (Rectangle<float> (r * 1.3f, r * 1.3f).withCentre (c));
    g.setColour (panelEdge); g.drawEllipse (Rectangle<float> (r * 1.3f, r * 1.3f).withCentre (c), 1.0f);
    const Point<float> tip = c.getPointOnCircumference (r * 0.6f, angle), base = c.getPointOnCircumference (r * 0.25f, angle);
    g.setColour (text); g.drawLine ({ base, tip }, 2.0f);
}

void LookAndFeel::drawToggleButton (Graphics& g, ToggleButton& b, bool highlighted, bool)
{
    auto r = b.getLocalBounds().toFloat().reduced (2.0f);
    const bool on = b.getToggleState();
    g.setColour (on ? greenDim : panel); g.fillRoundedRectangle (r, 3.0f);
    g.setColour (on ? green : (highlighted ? dim : panelEdge)); g.drawRoundedRectangle (r, 3.0f, 1.0f);
    g.setColour (on ? text : dim);
    g.setFont (FontOptions (12.0f, Font::bold));
    g.drawText (b.getButtonText(), r, Justification::centred);
}

void LookAndFeel::drawComboBox (Graphics& g, int w, int h, bool, int, int, int, int, ComboBox&)
{
    auto r = Rectangle<float> (0, 0, (float) w, (float) h).reduced (1.0f);
    g.setColour (panel); g.fillRoundedRectangle (r, 3.0f);
    g.setColour (panelEdge); g.drawRoundedRectangle (r, 3.0f, 1.0f);
    Path arrow; const float ax = (float) w - 12.0f, ay = (float) h * 0.5f;
    arrow.addTriangle (ax - 4, ay - 2, ax + 4, ay - 2, ax, ay + 3);
    g.setColour (green); g.fillPath (arrow);
}
} // namespace xazaui

namespace
{
using namespace xaza::tne;
const juce::Colour bandColours[numBands] = { juce::Colour (0xffe0b341), juce::Colour (0xffe8834f), juce::Colour (0xff4fb3e8), juce::Colour (0xffc77de8) };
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
    const auto r = plot();
    g.setColour (panel); g.fillRoundedRectangle (getLocalBounds().toFloat(), 4.0f);
    g.setColour (panelEdge); g.drawRoundedRectangle (getLocalBounds().toFloat(), 4.0f, 1.0f);
    const auto p = proc.readParams();
    const double fs = proc.sampleRateForUi();
    g.setFont (FontOptions (10.0f));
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
    g.setColour (green); g.strokePath (pathFor (0, -1), PathStrokeType (2.4f));
    for (int b = 0; b < numBands; ++b)
    {
        const auto& d = p.bands[(size_t) b];
        if (! d.on) continue;
        const auto c = Point<float> (freqToX (d.freq), dbToY (d.gainDb));
        g.setColour (bandColours[b]); g.fillEllipse (Rectangle<float> (16, 16).withCentre (c));
        g.setColour (background); g.setFont (FontOptions (10.0f, Font::bold));
        g.drawText (String (b + 1), Rectangle<float> (16, 16).withCentre (c), Justification::centred);
    }
    g.setColour (dim); g.setFont (FontOptions (10.0f));
    g.drawText (routed ? "green: mid   amber: side" : "drag nodes, wheel = width", r.reduced (6, 4).toNearestInt(), Justification::topRight);
}

// ----------------------------------------------------------------------------------------- editor
ToneEqEditor::ToneEqEditor (ToneEqProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);
    content.addAndMakeVisible (curve);
    for (int b = 0; b < numBands; ++b)
    {
        auto& c = cols[(size_t) b];
        setupKnob (c.gain, "GAIN", "Band gain (-12 to +12 dB).", ToneEqProcessor::bandId (b, "Gain"));
        setupKnob (c.freq, "FREQ", "Band frequency (inside this band's range).", ToneEqProcessor::bandId (b, "Freq"));
        setupKnob (c.width, "WIDTH", "Bell width in octaves (0.3 to 4).", ToneEqProcessor::bandId (b, "Width"));
        for (auto* k : { &c.gain, &c.freq, &c.width }) k->slider.setColour (Slider::rotarySliderFillColourId, bandColours[b]);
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

    setResizable (true, true);
    setResizeLimits (designW * 6 / 10, designH * 6 / 10, designW * 2, designH * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) designW / designH);
    setSize (designW, designH);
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
    k.label.setFont (FontOptions (11.0f, Font::bold));
    k.attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.state, paramId, k.slider);
    content.addAndMakeVisible (k.slider);
    content.addAndMakeVisible (k.label);
}

void ToneEqEditor::resized()
{
    content.setBounds (0, 0, designW, designH);
    content.setTransform (AffineTransform::scale ((float) getWidth() / designW, (float) getHeight() / designH));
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
    repaint (sideArea);
}

void ToneEqEditor::paint (Graphics& g)
{
    using namespace xazaui;
    g.fillAll (background);
    g.addTransform (content.getTransform());
    g.setColour (text); g.setFont (FontOptions (19.0f, Font::bold));
    g.drawText ("XAZA TONE EQ", 16, 8, 340, 24, Justification::centredLeft);
    g.setColour (green); g.setFont (FontOptions (10.0f));
    g.drawText ("XAZAINSPAIN AUDIO TECHNOLOGIES", 16, 30, 300, 14, Justification::centredLeft);
    g.setColour (panelEdge); g.drawHorizontalLine (56, 0.0f, (float) designW);

    for (int b = 0; b < numBands; ++b)
    {
        const auto a = cols[(size_t) b].area;
        g.setColour (panel); g.fillRoundedRectangle (a.toFloat(), 4.0f);
        g.setColour (bandColours[b].withAlpha (0.6f)); g.drawRoundedRectangle (a.toFloat(), 4.0f, 1.0f);
        g.setColour (bandColours[b]); g.setFont (FontOptions (12.0f, Font::bold));
        g.drawText (bandNames[b], a.reduced (8, 6).removeFromTop (22), Justification::centredLeft);
    }
    g.setColour (panel); g.fillRoundedRectangle (sideArea.toFloat(), 4.0f);
    g.setColour (panelEdge); g.drawRoundedRectangle (sideArea.toFloat(), 4.0f, 1.0f);
    auto s = sideArea.reduced (10, 8);
    g.setColour (dim); g.setFont (FontOptions (10.0f, Font::bold));
    g.drawText ("LEVEL", s.removeFromTop (14), Justification::centredLeft);
    s.removeFromTop (4 + 30 + 4);
    const float ag = proc.meters().autoGainDb.load (std::memory_order_relaxed);
    const bool agOn = proc.state.getRawParameterValue ("autoGain")->load() > 0.5f;
    g.drawText ("AUTO GAIN", s.removeFromTop (13), Justification::centredLeft);
    g.setColour (agOn ? text : dim); g.setFont (FontOptions (15.0f, Font::bold));
    g.drawText (agOn ? (ag >= 0.0f ? "+" : "") + String (ag, 2) + " dB" : String ("off"), s.removeFromTop (22), Justification::centredLeft);
    s.setY (output.slider.getBottom() + 12);
    auto line = [&] (const String& name, float value)
    {
        auto r = s.removeFromTop (32);
        g.setColour (dim); g.setFont (FontOptions (10.0f, Font::bold)); g.drawText (name, r.removeFromTop (13), Justification::centredLeft);
        g.setColour (value > -0.1f ? red : text); g.setFont (FontOptions (14.0f, Font::bold));
        g.drawText (value <= -119.0f ? String ("-inf") : String (value, 1) + " dBFS", r, Justification::centredLeft);
    };
    line ("IN PEAK", inPeak);
    line ("OUT PEAK", outPk);
    g.setColour (dim); g.setFont (FontOptions (10.0f, Font::bold));
    g.drawText ("LATENCY  0 smp", s.removeFromTop (16), Justification::centredLeft);
}
