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
using namespace xaza::phq;
const juce::Colour bandColours[numBands] = { juce::Colour (0xff2fd67b), juce::Colour (0xff4fb3e8), juce::Colour (0xffe0b341),
                                             juce::Colour (0xffc77de8), juce::Colour (0xffe8834f), juce::Colour (0xff7fe0d0) };
const char* typeNames[] = { "Bell", "Low Shelf", "High Shelf", "Low Cut", "High Cut", "Notch" };
const char* routeNames[] = { "Stereo", "Mid", "Side" };

/** Response of the designed sections on a path, sections designed once per call site. */
struct CurveCache
{
    std::array<Sections, numBands> secs {};
    std::array<bool, numBands> mid {}, side {};
    void build (const Params& p, double fs)
    {
        for (int b = 0; b < numBands; ++b)
        {
            const auto& d = p.bands[(size_t) b];
            designBand (d, fs, secs[(size_t) b]);
            mid[(size_t) b] = d.on && bandOnPath (d, 0);
            side[(size_t) b] = d.on && bandOnPath (d, 1);
        }
    }
    double db (double f, double fs, int path, int only = -1) const
    {
        std::complex<double> h { 1.0, 0.0 };
        for (int b = 0; b < numBands; ++b)
        {
            if (only >= 0 && b != only) continue;
            if (only < 0 && ! (path == 0 ? mid : side)[(size_t) b]) continue;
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
        for (auto* w : { "Freq", "Gain" }) if (auto* p = proc.state.getParameter (PhaseEqProcessor::bandId (dragging, w))) p->beginChangeGesture();
    }
}

void CurveView::mouseDrag (const MouseEvent& e)
{
    if (dragging < 0) return;
    setParam (PhaseEqProcessor::bandId (dragging, "Freq"), (float) xToFreq (e.position.x));
    const auto t = (BandType) (int) proc.state.getRawParameterValue (PhaseEqProcessor::bandId (dragging, "Type"))->load();
    if (usesGain (t)) setParam (PhaseEqProcessor::bandId (dragging, "Gain"), (float) yToDb (e.position.y));
}

void CurveView::mouseUp (const MouseEvent&)
{
    if (dragging >= 0)
        for (auto* w : { "Freq", "Gain" }) if (auto* p = proc.state.getParameter (PhaseEqProcessor::bandId (dragging, w))) p->endChangeGesture();
    dragging = -1;
}

void CurveView::mouseDoubleClick (const MouseEvent& e)
{
    if (hitBand (e.position) >= 0) return;
    const auto p = proc.readParams();
    for (int b = 0; b < numBands; ++b)
        if (! p.bands[(size_t) b].on)
        {
            setParam (PhaseEqProcessor::bandId (b, "Type"), 0.0f);
            setParam (PhaseEqProcessor::bandId (b, "Freq"), (float) xToFreq (e.position.x));
            setParam (PhaseEqProcessor::bandId (b, "Gain"), (float) yToDb (e.position.y));
            setParam (PhaseEqProcessor::bandId (b, "Q"), 1.0f);
            setParam (PhaseEqProcessor::bandId (b, "On"), 1.0f);
            if (onSelect) onSelect (b);
            return;
        }
}

void CurveView::mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& w)
{
    const int b = hitBand (e.position) >= 0 ? hitBand (e.position) : selected;
    const auto id = PhaseEqProcessor::bandId (b, "Q");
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
    const double top = std::min (fHi, 0.499 * fs);
    auto pathFor = [&] (int path, int only)
    {
        Path pa;
        for (float x = r.getX(); x <= r.getRight(); x += 1.5f)
        {
            const double f = xToFreq (x);
            if (f > top) break;
            const auto pt = Point<float> (x, dbToY (cc.db (f, fs, path, only) + (only < 0 ? p.outputDb : 0.0)));
            if (x == r.getX()) pa.startNewSubPath (pt); else pa.lineTo (pt);
        }
        return pa;
    };
    for (int b = 0; b < numBands; ++b)
        if (p.bands[(size_t) b].on)
        {
            g.setColour (bandColours[b].withAlpha (b == selected ? 0.6f : 0.25f));
            g.strokePath (pathFor (0, b), PathStrokeType (1.0f));
        }
    bool msDiffers = false;
    for (const auto& d : p.bands) msDiffers = msDiffers || (d.on && d.route != Route::Stereo);
    if (msDiffers)
    {
        g.setColour (warn); g.strokePath (pathFor (1, -1), PathStrokeType (2.0f));
    }
    g.setColour (green); g.strokePath (pathFor (0, -1), PathStrokeType (2.4f));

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
    auto box = Rectangle<float> (r.getX() + 6, r.getY() + 4, 300, 38);
    g.setColour (background.withAlpha (0.85f)); g.fillRoundedRectangle (box, 3.0f);
    g.setColour (bandColours[selected]); g.drawRoundedRectangle (box, 3.0f, 1.0f);
    g.setFont (FontOptions (12.0f, Font::bold)); g.setColour (text);
    String l1 = "BAND " + String (selected + 1) + "  " + typeNames[(int) d.type] + "  " + routeNames[(int) d.route] + (d.on ? "" : "  (off)");
    String l2 = (d.freq >= 1000.0 ? String (d.freq / 1000.0, 2) + " kHz" : String (d.freq, 1) + " Hz")
              + (usesGain (d.type) ? "   " + String (d.gainDb, 2) + " dB" : "")
              + ((d.type == BandType::LowCut || d.type == BandType::HighCut) ? "   " + String (slopesDbPerOct[d.slope]) + " dB/oct" : "   Q " + String (d.q, 2));
    g.drawText (l1, box.reduced (8, 3).removeFromTop (16), Justification::centredLeft);
    g.setColour (bandColours[selected]);
    g.drawText (l2, box.reduced (8, 3).removeFromBottom (16), Justification::centredLeft);
    g.setColour (dim); g.setFont (FontOptions (10.0f));
    g.drawText (msDiffers ? "green: mid / mono   amber: side" : "drag nodes, wheel = Q, double-click = new band", r.reduced (6, 4).toNearestInt(), Justification::topRight);
}

// ----------------------------------------------------------------------------------------- editor
PhaseEqEditor::PhaseEqEditor (PhaseEqProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);
    content.addAndMakeVisible (curve);
    curve.onSelect = [this] (int b) { selectBand (b); };
    setupKnob (freq, "FREQ", "Band frequency (10 Hz to 30 kHz).");
    setupKnob (gain, "GAIN", "Band gain, bell and shelves (-24 to +24 dB).");
    setupKnob (q, "Q", "Bandwidth (bells, notch, shelf slope, 12 dB/oct cut resonance).");
    setupKnob (blend, "BLEND", "Mixed mode only: 0 % = linear phase, 100 % = minimum phase response (pre-ringing falls as it rises).");
    setupKnob (output, "OUTPUT", "Output gain.");
    blend.attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.state, "blend", blend.slider);
    output.attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.state, "output", output.slider);
    type.addItemList ({ "Bell", "Low Shelf", "High Shelf", "Low Cut", "High Cut", "Notch" }, 1);
    slope.addItemList ({ "12 dB/oct", "24 dB/oct", "36 dB/oct", "48 dB/oct" }, 1);
    route.addItemList ({ "Stereo", "Mid", "Side" }, 1);
    mode.addItemList ({ "Minimum phase", "Linear phase", "Mixed phase" }, 1);
    type.setTooltip ("Band shape."); slope.setTooltip ("Cut slope."); route.setTooltip ("Stereo: both. Mid: centre only. Side: side only.");
    mode.setTooltip ("Minimum: no latency, analog-like phase. Linear: no phase shift, pre-ringing, latency ~90 ms. Mixed: phase = Blend x minimum phase, same latency as Linear.");
    bandOn.setTooltip ("Band on / off.");
    for (auto* c : { &type, &slope, &route, &mode }) content.addAndMakeVisible (*c);
    content.addAndMakeVisible (bandOn);
    modeAtt = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (proc.state, "mode", mode);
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
    for (const auto& fp : PhaseEqProcessor::factoryPresets()) presets.addItem (fp.name, id++);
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

PhaseEqEditor::~PhaseEqEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void PhaseEqEditor::setupKnob (Knob& k, const char* name, const char* tip)
{
    k.slider.setTextBoxStyle (Slider::TextBoxBelow, false, 80, 18);
    k.slider.setTooltip (tip);
    k.label.setText (name, dontSendNotification);
    k.label.setJustificationType (Justification::centred);
    k.label.setFont (FontOptions (11.0f, Font::bold));
    content.addAndMakeVisible (k.slider);
    content.addAndMakeVisible (k.label);
}

void PhaseEqEditor::selectBand (int b)
{
    selected = curve.selected = b;
    freq.attachment.reset(); gain.attachment.reset(); q.attachment.reset();
    onAtt.reset(); typeAtt.reset(); slopeAtt.reset(); routeAtt.reset();
    freq.attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.state, PhaseEqProcessor::bandId (b, "Freq"), freq.slider);
    gain.attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.state, PhaseEqProcessor::bandId (b, "Gain"), gain.slider);
    q.attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.state, PhaseEqProcessor::bandId (b, "Q"), q.slider);
    onAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.state, PhaseEqProcessor::bandId (b, "On"), bandOn);
    typeAtt = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (proc.state, PhaseEqProcessor::bandId (b, "Type"), type);
    slopeAtt = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (proc.state, PhaseEqProcessor::bandId (b, "Slope"), slope);
    routeAtt = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (proc.state, PhaseEqProcessor::bandId (b, "Route"), route);
    for (int i = 0; i < numBands; ++i) bandButtons[(size_t) i].setToggleState (i == b, dontSendNotification);
    for (auto* k : { &freq, &gain, &q }) k->slider.setColour (Slider::rotarySliderFillColourId, bandColours[b]);
    curve.repaint();
    repaint();
}

void PhaseEqEditor::resized()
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

    auto s = sideArea.reduced (10, 8);
    s.removeFromTop (16);
    mode.setBounds (s.removeFromTop (26));
    s.removeFromTop (8);
    auto placeKnob = [] (Knob& k, Rectangle<int> r) { k.label.setBounds (r.removeFromTop (16)); k.slider.setBounds (r); };
    placeKnob (blend, s.removeFromTop (100).reduced (20, 0));
    s.removeFromTop (4);
    placeKnob (output, s.removeFromTop (100).reduced (20, 0));

    auto st = stripArea.reduced (10, 8);
    auto buttons = st.removeFromLeft (150);
    buttons.removeFromTop (18);
    for (int i = 0; i < numBands; ++i)
    {
        auto row = buttons.removeFromTop (i == 3 ? 0 : 0);
        juce::ignoreUnused (row);
    }
    const int bw = 46, bh = 40;
    for (int i = 0; i < numBands; ++i)
        bandButtons[(size_t) i].setBounds (buttons.getX() + (i % 3) * (bw + 4), buttons.getY() + (i / 3) * (bh + 6), bw, bh);
    st.removeFromLeft (10);
    auto combos = st.removeFromLeft (170);
    combos.removeFromTop (6);
    bandOn.setBounds (combos.removeFromTop (24).removeFromLeft (60));
    combos.removeFromTop (4);
    type.setBounds (combos.removeFromTop (24));
    combos.removeFromTop (4);
    slope.setBounds (combos.removeFromTop (24));
    combos.removeFromTop (4);
    route.setBounds (combos.removeFromTop (24));
    st.removeFromLeft (10);
    const int kw = st.getWidth() / 3;
    placeKnob (freq, st.removeFromLeft (kw).reduced (6, 0));
    placeKnob (gain, st.removeFromLeft (kw).reduced (6, 0));
    placeKnob (q, st.reduced (6, 0));
}

void PhaseEqEditor::timerCallback()
{
    auto& m = proc.meters();
    auto fall = [] (float current, float v) { return v >= current ? v : jmax (v, current - 1.5f); };
    inPeak = fall (inPeak, m.inPeakDb.load());
    outPk = fall (outPk, m.outPeakDb.load());
    const auto t = (BandType) (int) proc.state.getRawParameterValue (PhaseEqProcessor::bandId (selected, "Type"))->load();
    gain.slider.setEnabled (usesGain (t));
    slope.setEnabled (t == BandType::LowCut || t == BandType::HighCut);
    blend.slider.setEnabled ((int) proc.state.getRawParameterValue ("mode")->load() == 2);
    curve.repaint();
    repaint (sideArea);
}

void PhaseEqEditor::paint (Graphics& g)
{
    using namespace xazaui;
    g.fillAll (background);
    g.addTransform (content.getTransform());

    g.setColour (text); g.setFont (FontOptions (19.0f, Font::bold));
    g.drawText ("XAZA PHASE EQ", 16, 8, 340, 24, Justification::centredLeft);
    g.setColour (green); g.setFont (FontOptions (10.0f));
    g.drawText ("XAZAINSPAIN AUDIO TECHNOLOGIES", 16, 30, 300, 14, Justification::centredLeft);
    g.setColour (panelEdge); g.drawHorizontalLine (56, 0.0f, (float) designW);

    for (auto a : { sideArea, stripArea })
    {
        g.setColour (panel); g.fillRoundedRectangle (a.toFloat(), 4.0f);
        g.setColour (panelEdge); g.drawRoundedRectangle (a.toFloat(), 4.0f, 1.0f);
    }
    g.setColour (dim); g.setFont (FontOptions (10.0f, Font::bold));
    g.drawText ("PHASE", sideArea.reduced (10, 6).removeFromTop (14), Justification::centredLeft);
    g.drawText ("BANDS", stripArea.reduced (10, 6).removeFromTop (14), Justification::centredLeft);

    // latency and peak readouts
    auto s = sideArea.reduced (10, 8).withTrimmedTop (16 + 26 + 8 + 100 + 4 + 100 + 6);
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
