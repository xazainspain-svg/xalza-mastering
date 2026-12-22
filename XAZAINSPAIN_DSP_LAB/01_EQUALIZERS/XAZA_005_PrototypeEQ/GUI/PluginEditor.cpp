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
using namespace xaza::pte;
const juce::Colour bandColours[numBands] = { juce::Colour (0xff2fd67b), juce::Colour (0xff4fb3e8), juce::Colour (0xffe0b341), juce::Colour (0xffc77de8),
                                             juce::Colour (0xffe8834f), juce::Colour (0xff7fe0d0), juce::Colour (0xffe86f9a), juce::Colour (0xffb8d65a) };
const char* typeNames[] = { "Bell", "Low Shelf", "High Shelf", "Low Cut", "High Cut", "Band Pass", "Notch", "Tilt", "All Pass" };
const char* routeNames[] = { "Stereo", "Left", "Right", "Mid", "Side" };
const char* protoNames[] = { "Butterworth", "Bessel", "Chebyshev 0.5 dB", "Linkwitz-Riley" };

/** Sections of every band designed once per repaint. */
struct CurveCache
{
    std::array<Sections, numBands> secs {};
    std::array<Route, numBands> route {};
    void build (const Params& p, double fs)
    {
        for (int b = 0; b < numBands; ++b) { designBand (p.bands[(size_t) b], fs, secs[(size_t) b]); route[(size_t) b] = p.bands[(size_t) b].route; }
    }
    double db (double f, double fs, Route view, int only = -1) const
    {
        std::complex<double> h { 1.0, 0.0 };
        for (int b = 0; b < numBands; ++b)
        {
            if (only >= 0 && b != only) continue;
            if (only < 0 && route[(size_t) b] != Route::Stereo && route[(size_t) b] != view) continue;
            const auto& s = secs[(size_t) b];
            for (int i = 0; i < s.count; ++i) h *= s.c[(size_t) i].response (f, fs);
        }
        return xaza::dsp::gainToDb (std::abs (h));
    }
};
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
    int best = -1; float bestD = 14.0f;
    for (int b = 0; b < numBands; ++b)
    {
        const auto& d = p.bands[(size_t) b];
        if (! d.on) continue;
        const Point<float> node (freqToX (d.freq), dbToY (usesGain (d.type) ? d.gainDb : 0.0));
        const float dist = node.getDistanceFrom (pt);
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
    {
        if (onSelect) onSelect (dragging);
        for (auto* w : { "Freq", "Gain" }) if (auto* p = proc.state.getParameter (PrototypeEqProcessor::bandId (dragging, w))) p->beginChangeGesture();
    }
}

void CurveView::mouseDrag (const MouseEvent& e)
{
    if (dragging < 0) return;
    setParam (PrototypeEqProcessor::bandId (dragging, "Freq"), (float) xToFreq (e.position.x));
    const auto t = (BandType) (int) proc.state.getRawParameterValue (PrototypeEqProcessor::bandId (dragging, "Type"))->load();
    if (usesGain (t)) setParam (PrototypeEqProcessor::bandId (dragging, "Gain"), (float) yToDb (e.position.y));
}

void CurveView::mouseUp (const MouseEvent&)
{
    if (dragging >= 0)
        for (auto* w : { "Freq", "Gain" }) if (auto* p = proc.state.getParameter (PrototypeEqProcessor::bandId (dragging, w))) p->endChangeGesture();
    dragging = -1;
}

void CurveView::mouseDoubleClick (const MouseEvent& e)
{
    if (hitBand (e.position) >= 0) return;
    const auto p = proc.readParams();
    for (int b = 0; b < numBands; ++b)
        if (! p.bands[(size_t) b].on)
        {
            setParam (PrototypeEqProcessor::bandId (b, "Type"), 0.0f);
            setParam (PrototypeEqProcessor::bandId (b, "Freq"), (float) xToFreq (e.position.x));
            setParam (PrototypeEqProcessor::bandId (b, "Gain"), (float) yToDb (e.position.y));
            setParam (PrototypeEqProcessor::bandId (b, "Q"), 1.0f);
            setParam (PrototypeEqProcessor::bandId (b, "On"), 1.0f);
            if (onSelect) onSelect (b);
            return;
        }
}

void CurveView::mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& w)
{
    const int b = hitBand (e.position) >= 0 ? hitBand (e.position) : selected;
    const auto id = PrototypeEqProcessor::bandId (b, "Q");
    const float q = proc.state.getRawParameterValue (id)->load();
    setParam (id, jlimit (0.1f, 30.0f, q * std::pow (2.0f, w.deltaY * 2.0f)));
}

void CurveView::paint (Graphics& g)
{
    using namespace xazaui;
    const auto r = plot();
    g.setColour (panel); g.fillRoundedRectangle (getLocalBounds().toFloat(), 4.0f);
    g.setColour (panelEdge); g.drawRoundedRectangle (getLocalBounds().toFloat(), 4.0f, 1.0f);
    g.setFont (FontOptions (10.0f));
    for (double f : { 20.0, 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0, 20000.0 })
    {
        const float x = freqToX (f);
        g.setColour (panelEdge); g.drawVerticalLine ((int) x, r.getY(), r.getBottom());
        g.setColour (dim.withAlpha (0.7f));
        g.drawText (f >= 1000.0 ? String ((int) (f / 1000.0)) + "k" : String ((int) f), (int) x - 15, (int) r.getBottom() + 2, 30, 12, Justification::centred);
    }
    for (double db = -24.0; db <= 24.0; db += 6.0)
    {
        const float y = dbToY (db);
        g.setColour (db == 0.0 ? dim.withAlpha (0.5f) : panelEdge); g.drawHorizontalLine ((int) y, r.getX(), r.getRight());
        g.setColour (dim.withAlpha (0.7f)); g.drawText (String ((int) db), (int) r.getX() - 28, (int) y - 6, 24, 12, Justification::centredRight);
    }

    const auto p = proc.readParams();
    const double fs = proc.sampleRateForUi();
    CurveCache cc; cc.build (p, fs);
    const Route view = p.bands[(size_t) selected].route;
    const double top = std::min (fHi, 0.499 * fs);
    auto pathFor = [&] (int only)
    {
        Path pa;
        for (float x = r.getX(); x <= r.getRight(); x += 1.5f)
        {
            const double f = xToFreq (x);
            if (f > top) break;
            const auto pt = Point<float> (x, dbToY (cc.db (f, fs, view, only) + (only < 0 ? p.outputDb : 0.0)));
            if (x == r.getX()) pa.startNewSubPath (pt); else pa.lineTo (pt);
        }
        return pa;
    };
    for (int b = 0; b < numBands; ++b)
        if (p.bands[(size_t) b].on)
        {
            g.setColour (bandColours[b].withAlpha (b == selected ? 0.6f : 0.25f));
            g.strokePath (pathFor (b), PathStrokeType (1.0f));
        }
    bool routed = false;
    for (const auto& d : p.bands) routed = routed || (d.on && d.route != Route::Stereo);
    g.setColour (view == Route::Stereo ? green : warn); g.strokePath (pathFor (-1), PathStrokeType (2.4f));

    for (int b = 0; b < numBands; ++b)
    {
        const auto& d = p.bands[(size_t) b];
        if (! d.on) continue;
        const auto c = Point<float> (freqToX (d.freq), dbToY (usesGain (d.type) ? d.gainDb : 0.0));
        g.setColour (bandColours[b]); g.fillEllipse (Rectangle<float> (16, 16).withCentre (c));
        if (b == selected) { g.setColour (text); g.drawEllipse (Rectangle<float> (21, 21).withCentre (c), 1.5f); }
        g.setColour (background); g.setFont (FontOptions (11.0f, Font::bold));
        g.drawText (String (b + 1), Rectangle<float> (16, 16).withCentre (c), Justification::centred);
    }

    // static readout of the selected band, fixed at the top left
    const auto& d = p.bands[(size_t) selected];
    auto box = Rectangle<float> (r.getX() + 6, r.getY() + 4, 330, 38);
    g.setColour (background.withAlpha (0.85f)); g.fillRoundedRectangle (box, 3.0f);
    g.setColour (bandColours[selected]); g.drawRoundedRectangle (box, 3.0f, 1.0f);
    g.setFont (FontOptions (12.0f, Font::bold)); g.setColour (text);
    const bool cut = isCut (d.type), shelf = d.type == BandType::LowShelf || d.type == BandType::HighShelf;
    String l1 = "BAND " + String (selected + 1) + "  " + typeNames[(int) d.type] + "  " + routeNames[(int) d.route] + (d.on ? "" : "  (off)");
    String l2 = (d.freq >= 1000.0 ? String (d.freq / 1000.0, 2) + " kHz" : String (d.freq, 1) + " Hz")
              + (usesGain (d.type) ? "   " + String (d.gainDb, 2) + " dB" : "")
              + (cut ? "   " + String (6 * effectiveOrder (d)) + " dB/oct " + protoNames[(int) d.proto]
                     : (shelf && d.order <= 1 ? String ("   6 dB/oct") : (usesQ (d.type, d.order) ? "   Q " + String (d.q, 2) : String())));
    g.drawText (l1, box.reduced (8, 3).removeFromTop (16), Justification::centredLeft);
    g.setColour (bandColours[selected]);
    g.drawText (l2, box.reduced (8, 3).removeFromBottom (16), Justification::centredLeft);
    g.setColour (dim); g.setFont (FontOptions (10.0f));
    const String hint = ! routed ? String ("drag nodes, wheel = Q, double-click = new band")
                      : view == Route::Stereo ? String ("curve: Stereo bands (select a routed band to see its channel)")
                                              : String ("curve: Stereo + ") + routeNames[(int) view] + " bands";
    g.drawText (hint,
                r.reduced (6, 4).toNearestInt(), Justification::topRight);
}

// ----------------------------------------------------------------------------------------- editor
PrototypeEqEditor::PrototypeEqEditor (PrototypeEqProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);
    content.addAndMakeVisible (curve);
    curve.onSelect = [this] (int b) { selectBand (b); };
    setupKnob (freq, "FREQ", "Band frequency (10 Hz to 30 kHz).");
    setupKnob (gain, "GAIN", "Band gain: bell, shelves and tilt (-24 to +24 dB).");
    setupKnob (q, "Q", "Bandwidth: bell, band pass, notch, all pass and 12 dB/oct shelves.");
    setupKnob (output, "OUTPUT", "Output gain.");
    output.attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.state, "output", output.slider);
    type.addItemList (PrototypeEqProcessor::typeNames(), 1);
    order.addItemList ({ "6 dB/oct", "12 dB/oct", "18 dB/oct", "24 dB/oct", "30 dB/oct", "36 dB/oct", "42 dB/oct", "48 dB/oct" }, 1);
    proto.addItemList (PrototypeEqProcessor::protoNames(), 1);
    route.addItemList (PrototypeEqProcessor::routeNames(), 1);
    type.setTooltip ("Band shape.");
    order.setTooltip ("Slope: cuts 6 to 48 dB/oct (Linkwitz-Riley rounds odd orders up); shelves 6 dB/oct or 12 dB/oct with Q.");
    proto.setTooltip ("Cut prototype. Butterworth: flattest passband. Bessel: flattest group delay, gentlest knee. Chebyshev: steepest knee, 0.5 dB ripple. Linkwitz-Riley: -6 dB at f, low and high cuts sum flat.");
    route.setTooltip ("Stereo: both channels. Left / Right: one channel. Mid: centre. Side: difference.");
    bandOn.setTooltip ("Band on / off.");
    for (auto* c : { &type, &order, &proto, &route }) content.addAndMakeVisible (*c);
    content.addAndMakeVisible (bandOn);
    for (int b = 0; b < numBands; ++b)
    {
        auto& bt = bandButtons[(size_t) b];
        bt.setButtonText (String (b + 1));
        bt.setClickingTogglesState (false);
        bt.setColour (TextButton::buttonColourId, xazaui::panel);
        bt.setColour (TextButton::buttonOnColourId, bandColours[b].darker (0.6f));
        bt.setColour (TextButton::textColourOffId, bandColours[b]);
        bt.setColour (TextButton::textColourOnId, xazaui::text);
        bt.onClick = [this, b] { selectBand (b); };
        content.addAndMakeVisible (bt);
    }
    int id = 1;
    for (const auto& fp : PrototypeEqProcessor::factoryPresets()) presets.addItem (fp.name, id++);
    presets.setTextWhenNothingSelected ("Factory presets");
    presets.onChange = [this] { proc.applyFactoryPreset (presets.getSelectedId() - 1); };
    content.addAndMakeVisible (presets);
    selectBand (0);

    setResizable (true, true);
    setResizeLimits (designW * 6 / 10, designH * 6 / 10, designW * 2, designH * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) designW / designH);
    setSize (designW, designH);
    startTimerHz (30);
}

PrototypeEqEditor::~PrototypeEqEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void PrototypeEqEditor::setupKnob (Knob& k, const char* name, const char* tip)
{
    k.slider.setTextBoxStyle (Slider::TextBoxBelow, false, 80, 18);
    k.slider.setTooltip (tip);
    k.label.setText (name, dontSendNotification);
    k.label.setJustificationType (Justification::centred);
    k.label.setFont (FontOptions (11.0f, Font::bold));
    content.addAndMakeVisible (k.slider);
    content.addAndMakeVisible (k.label);
}

void PrototypeEqEditor::selectBand (int b)
{
    selected = curve.selected = b;
    freq.attachment.reset(); gain.attachment.reset(); q.attachment.reset();
    onAtt.reset(); typeAtt.reset(); orderAtt.reset(); protoAtt.reset(); routeAtt.reset();
    freq.attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.state, PrototypeEqProcessor::bandId (b, "Freq"), freq.slider);
    gain.attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.state, PrototypeEqProcessor::bandId (b, "Gain"), gain.slider);
    q.attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.state, PrototypeEqProcessor::bandId (b, "Q"), q.slider);
    onAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.state, PrototypeEqProcessor::bandId (b, "On"), bandOn);
    typeAtt = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (proc.state, PrototypeEqProcessor::bandId (b, "Type"), type);
    orderAtt = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (proc.state, PrototypeEqProcessor::bandId (b, "Order"), order);
    protoAtt = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (proc.state, PrototypeEqProcessor::bandId (b, "Proto"), proto);
    routeAtt = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (proc.state, PrototypeEqProcessor::bandId (b, "Route"), route);
    for (int i = 0; i < numBands; ++i) bandButtons[(size_t) i].setToggleState (i == b, dontSendNotification);
    for (auto* k : { &freq, &gain, &q }) k->slider.setColour (Slider::rotarySliderFillColourId, bandColours[b]);
    curve.repaint();
    repaint();
}

void PrototypeEqEditor::resized()
{
    content.setBounds (0, 0, designW, designH);
    content.setTransform (AffineTransform::scale ((float) getWidth() / designW, (float) getHeight() / designH));

    auto header = Rectangle<int> (0, 0, designW, 56).reduced (16, 12);
    presets.setBounds (header.removeFromRight (220));

    auto body = Rectangle<int> (0, 56, designW, designH - 56).reduced (16, 10);
    sideArea = body.removeFromRight (170);
    body.removeFromRight (12);
    stripArea = body.removeFromBottom (128);
    body.removeFromBottom (8);
    curve.setBounds (body);

    auto placeKnob = [] (Knob& k, Rectangle<int> r) { k.label.setBounds (r.removeFromTop (14)); k.slider.setBounds (r); };
    auto s = sideArea.reduced (10, 8);
    s.removeFromTop (14);
    placeKnob (output, s.removeFromTop (96).reduced (24, 0));

    auto row1 = stripArea.reduced (10, 8);
    row1.removeFromTop (14);
    auto buttons = row1.removeFromLeft (200);
    const int bw = 46, bh = 38;
    for (int i = 0; i < numBands; ++i)
        bandButtons[(size_t) i].setBounds (buttons.getX() + (i % 4) * (bw + 4), buttons.getY() + 4 + (i / 4) * (bh + 6), bw, bh);
    row1.removeFromLeft (10);
    auto combos = row1.removeFromLeft (300);
    auto top = combos.removeFromTop (22);
    bandOn.setBounds (top.removeFromLeft (60));
    top.removeFromLeft (6);
    route.setBounds (top.removeFromLeft (110));
    top.removeFromLeft (6);
    type.setBounds (top);
    combos.removeFromTop (8);
    auto mid = combos.removeFromTop (22);
    order.setBounds (mid.removeFromLeft (110));
    mid.removeFromLeft (6);
    proto.setBounds (mid);
    row1.removeFromLeft (10);
    const int kw = row1.getWidth() / 3;
    placeKnob (freq, row1.removeFromLeft (kw).reduced (4, 0));
    placeKnob (gain, row1.removeFromLeft (kw).reduced (4, 0));
    placeKnob (q, row1.reduced (4, 0));
}

void PrototypeEqEditor::timerCallback()
{
    auto& m = proc.meters();
    auto fall = [] (float current, float v) { return v >= current ? v : jmax (v, current - 1.5f); };
    inPeak = fall (inPeak, m.inPeakDb.load());
    outPk = fall (outPk, m.outPeakDb.load());
    const auto t = (BandType) (int) proc.state.getRawParameterValue (PrototypeEqProcessor::bandId (selected, "Type"))->load();
    const int ord = (int) proc.state.getRawParameterValue (PrototypeEqProcessor::bandId (selected, "Order"))->load() + 1;
    gain.slider.setEnabled (usesGain (t));
    q.slider.setEnabled (usesQ (t, ord));
    order.setEnabled (isCut (t) || t == BandType::LowShelf || t == BandType::HighShelf);
    proto.setEnabled (isCut (t));
    curve.repaint();
    repaint (sideArea);
}

void PrototypeEqEditor::paint (Graphics& g)
{
    using namespace xazaui;
    g.fillAll (background);
    g.addTransform (content.getTransform());

    g.setColour (text); g.setFont (FontOptions (19.0f, Font::bold));
    g.drawText ("XAZA PROTOTYPE EQ", 16, 8, 340, 24, Justification::centredLeft);
    g.setColour (green); g.setFont (FontOptions (10.0f));
    g.drawText ("XAZAINSPAIN AUDIO TECHNOLOGIES", 16, 30, 300, 14, Justification::centredLeft);
    g.setColour (panelEdge); g.drawHorizontalLine (56, 0.0f, (float) designW);

    for (auto a : { sideArea, stripArea })
    {
        g.setColour (panel); g.fillRoundedRectangle (a.toFloat(), 4.0f);
        g.setColour (panelEdge); g.drawRoundedRectangle (a.toFloat(), 4.0f, 1.0f);
    }
    g.setColour (dim); g.setFont (FontOptions (10.0f, Font::bold));
    g.drawText ("OUTPUT", sideArea.reduced (10, 6).removeFromTop (14), Justification::centredLeft);
    g.drawText ("BANDS", stripArea.reduced (10, 6).removeFromTop (14), Justification::centredLeft);

    // latency and peak readouts
    auto s = sideArea.reduced (10, 8).withTrimmedTop (14 + 96 + 6);
    const int lat = proc.latencySamples();
    g.setColour (dim); g.setFont (FontOptions (10.0f, Font::bold));
    g.drawText ("LATENCY", s.removeFromTop (13), Justification::centredLeft);
    g.setColour (text); g.setFont (FontOptions (13.0f, Font::bold));
    g.drawText (String (lat) + " smp  (" + String (1000.0 * lat / proc.sampleRateForUi(), 1) + " ms)", s.removeFromTop (18), Justification::centredLeft);
    auto line = [&] (const String& name, float value)
    {
        auto r = s.removeFromTop (30);
        g.setColour (dim); g.setFont (FontOptions (10.0f, Font::bold)); g.drawText (name, r.removeFromTop (13), Justification::centredLeft);
        g.setColour (value > -0.1f ? red : text); g.setFont (FontOptions (14.0f, Font::bold));
        g.drawText (value <= -119.0f ? String ("-inf") : String (value, 1) + " dBFS", r, Justification::centredLeft);
    };
    line ("IN PEAK", inPeak);
    line ("OUT PEAK", outPk);

}
