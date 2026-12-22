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
using namespace xaza::pde;
const juce::Colour bandColours[numBands] = { juce::Colour (0xff2fd67b), juce::Colour (0xff4fb3e8), juce::Colour (0xffe0b341),
                                             juce::Colour (0xffc77de8), juce::Colour (0xffe8834f), juce::Colour (0xff7fe0d0) };
const char* typeNames[] = { "Bell", "Low Shelf", "High Shelf", "Low Cut", "High Cut" };
const char* routeNames[] = { "Stereo", "Mid", "Side" };

/** Response of the parallel network (and series cuts) on a path, filters designed once per call site. */
struct CurveCache
{
    std::array<CutSections, numBands> cuts {};
    std::array<BiquadCoeffs, numBands> br {};
    std::array<double, numBands> mul {};
    std::array<bool, numBands> par {}, mid {}, side {};
    void build (const Params& p, double fs, const float* offsets = nullptr)
    {
        for (int b = 0; b < numBands; ++b)
        {
            const auto& d = p.bands[(size_t) b];
            par[(size_t) b] = d.on && isParallel (d.type);
            designCut (d, fs, cuts[(size_t) b]);
            if (par[(size_t) b]) br[(size_t) b] = branchFilter (d, fs);
            mul[(size_t) b] = xaza::dsp::dbToGain (d.gainDb + (offsets != nullptr ? (double) offsets[b] : 0.0)) - 1.0;
            mid[(size_t) b] = d.on && bandOnPath (d, 0);
            side[(size_t) b] = d.on && bandOnPath (d, 1);
        }
    }
    double db (double f, double fs, int path, int only = -1) const
    {
        std::complex<double> cut { 1.0, 0.0 }, sum { 1.0, 0.0 };
        for (int b = 0; b < numBands; ++b)
        {
            if (only >= 0 && b != only) continue;
            if (only < 0 && ! (path == 0 ? mid : side)[(size_t) b]) continue;
            if (par[(size_t) b]) sum += mul[(size_t) b] * br[(size_t) b].response (f, fs);
            const auto& s = cuts[(size_t) b];
            for (int i = 0; i < s.count; ++i) cut *= s.c[(size_t) i].response (f, fs);
        }
        return xaza::dsp::gainToDb (std::abs (cut * sum));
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
        for (auto* w : { "Freq", "Gain" }) if (auto* p = proc.state.getParameter (ParallelDynEqProcessor::bandId (dragging, w))) p->beginChangeGesture();
    }
}

void CurveView::mouseDrag (const MouseEvent& e)
{
    if (dragging < 0) return;
    setParam (ParallelDynEqProcessor::bandId (dragging, "Freq"), (float) xToFreq (e.position.x));
    const auto t = (BandType) (int) proc.state.getRawParameterValue (ParallelDynEqProcessor::bandId (dragging, "Type"))->load();
    if (usesGain (t)) setParam (ParallelDynEqProcessor::bandId (dragging, "Gain"), (float) yToDb (e.position.y));
}

void CurveView::mouseUp (const MouseEvent&)
{
    if (dragging >= 0)
        for (auto* w : { "Freq", "Gain" }) if (auto* p = proc.state.getParameter (ParallelDynEqProcessor::bandId (dragging, w))) p->endChangeGesture();
    dragging = -1;
}

void CurveView::mouseDoubleClick (const MouseEvent& e)
{
    if (hitBand (e.position) >= 0) return;
    const auto p = proc.readParams();
    for (int b = 0; b < numBands; ++b)
        if (! p.bands[(size_t) b].on)
        {
            setParam (ParallelDynEqProcessor::bandId (b, "Type"), 0.0f);
            setParam (ParallelDynEqProcessor::bandId (b, "Freq"), (float) xToFreq (e.position.x));
            setParam (ParallelDynEqProcessor::bandId (b, "Gain"), (float) yToDb (e.position.y));
            setParam (ParallelDynEqProcessor::bandId (b, "Q"), 1.0f);
            setParam (ParallelDynEqProcessor::bandId (b, "On"), 1.0f);
            if (onSelect) onSelect (b);
            return;
        }
}

void CurveView::mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& w)
{
    const int b = hitBand (e.position) >= 0 ? hitBand (e.position) : selected;
    const auto id = ParallelDynEqProcessor::bandId (b, "Q");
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
    float offs[numBands];
    for (int b = 0; b < numBands; ++b) offs[b] = proc.meters().offsetDb[(size_t) b].load (std::memory_order_relaxed);
    CurveCache cc, cs; cc.build (p, fs, offs); cs.build (p, fs);
    const double top = std::min (fHi, 0.499 * fs);
    auto pathFor = [&] (int path, int only, const CurveCache& cc)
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
            g.strokePath (pathFor (0, b, cc), PathStrokeType (1.0f));
        }
    bool msDiffers = false;
    for (const auto& d : p.bands) msDiffers = msDiffers || (d.on && d.route != Route::Stereo);
    if (msDiffers)
    {
        g.setColour (warn.withAlpha (0.35f)); g.strokePath (pathFor (1, -1, cs), PathStrokeType (1.2f));
        g.setColour (warn); g.strokePath (pathFor (1, -1, cc), PathStrokeType (2.0f));
    }
    g.setColour (green.withAlpha (0.35f)); g.strokePath (pathFor (0, -1, cs), PathStrokeType (1.2f));
    g.setColour (green); g.strokePath (pathFor (0, -1, cc), PathStrokeType (2.4f));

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
ParallelDynEqEditor::ParallelDynEqEditor (ParallelDynEqProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);
    content.addAndMakeVisible (curve);
    curve.onSelect = [this] (int b) { selectBand (b); };
    setupKnob (freq, "FREQ", "Band frequency (10 Hz to 30 kHz).");
    setupKnob (gain, "GAIN", "Band gain, bell and shelves (-24 to +24 dB).");
    setupKnob (q, "Q", "Bandwidth (bells, notch, shelf slope, 12 dB/oct cut resonance).");
    setupKnob (thr, "THRESHOLD", "Band level (RMS of the band's own region) where the dynamic gain starts.");
    setupKnob (ratio, "RATIO", "How fast the dynamic gain grows above the threshold (1:1 = none).");
    setupKnob (range, "RANGE", "Largest dynamic gain: negative cuts the band when it is loud, positive boosts it.");
    setupKnob (att, "ATTACK", "Time constant while the dynamic gain grows.");
    setupKnob (rel, "RELEASE", "Time constant while the dynamic gain returns.");
    setupKnob (output, "OUTPUT", "Output gain.");
    output.attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.state, "output", output.slider);
    setupKnob (cThr, "THRESHOLD", "Wideband compressor threshold (RMS after the EQ).");
    setupKnob (cRatio, "RATIO", "Wideband compressor ratio.");
    setupKnob (cAtt, "ATTACK", "Wideband compressor attack.");
    setupKnob (cRel, "RELEASE", "Wideband compressor release.");
    setupKnob (cMakeup, "MAKEUP", "Wideband compressor makeup gain.");
    const std::pair<Knob*, const char*> compKnobs[] = { { &cThr, "compThr" }, { &cRatio, "compRatio" }, { &cAtt, "compAtt" }, { &cRel, "compRel" }, { &cMakeup, "compMakeup" } };
    for (auto [k, id] : compKnobs)
    {
        k->attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.state, id, k->slider);
        k->slider.setColour (Slider::rotarySliderFillColourId, xazaui::green);
        k->slider.setTextBoxStyle (Slider::TextBoxBelow, false, 70, 16);
    }
    compOnAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.state, "compOn", compOn);
    compOn.setTooltip ("Wideband compressor after the EQ (feed-forward, latency 0).");
    scOn.setTooltip ("Detect this band on the external sidechain input (filtered by the band) instead of the main signal.");
    soloOn.setTooltip ("Listen to this band's region only.");
    for (auto* b : { &scOn, &soloOn, &compOn }) content.addAndMakeVisible (*b);
    type.addItemList ({ "Bell", "Low Shelf", "High Shelf", "Low Cut", "High Cut" }, 1);
    slope.addItemList ({ "12 dB/oct", "24 dB/oct", "36 dB/oct", "48 dB/oct" }, 1);
    route.addItemList ({ "Stereo", "Mid", "Side" }, 1);
    type.setTooltip ("Band shape."); slope.setTooltip ("Cut slope."); route.setTooltip ("Stereo: both. Mid: centre only. Side: side only.");
    dynOn.setTooltip ("Dynamic band: its gain follows the level of its own frequency region (bells and shelves).");
    bandOn.setTooltip ("Band on / off.");
    for (auto* c : { &type, &slope, &route }) content.addAndMakeVisible (*c);
    content.addAndMakeVisible (dynOn);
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
    for (const auto& fp : ParallelDynEqProcessor::factoryPresets()) presets.addItem (fp.name, id++);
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

ParallelDynEqEditor::~ParallelDynEqEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void ParallelDynEqEditor::setupKnob (Knob& k, const char* name, const char* tip)
{
    k.slider.setTextBoxStyle (Slider::TextBoxBelow, false, 80, 18);
    k.slider.setTooltip (tip);
    k.label.setText (name, dontSendNotification);
    k.label.setJustificationType (Justification::centred);
    k.label.setFont (FontOptions (11.0f, Font::bold));
    content.addAndMakeVisible (k.slider);
    content.addAndMakeVisible (k.label);
}

void ParallelDynEqEditor::selectBand (int b)
{
    selected = curve.selected = b;
    freq.attachment.reset(); gain.attachment.reset(); q.attachment.reset();
    onAtt.reset(); typeAtt.reset(); slopeAtt.reset(); routeAtt.reset(); dynAtt.reset(); scAtt.reset(); soloAtt.reset();
    scAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.state, ParallelDynEqProcessor::bandId (b, "Sc"), scOn);
    soloAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.state, ParallelDynEqProcessor::bandId (b, "Solo"), soloOn);
    for (auto* k : { &thr, &ratio, &range, &att, &rel }) k->attachment.reset();
    dynAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.state, ParallelDynEqProcessor::bandId (b, "Dyn"), dynOn);
    thr.attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.state, ParallelDynEqProcessor::bandId (b, "Thr"), thr.slider);
    ratio.attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.state, ParallelDynEqProcessor::bandId (b, "Ratio"), ratio.slider);
    range.attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.state, ParallelDynEqProcessor::bandId (b, "Range"), range.slider);
    att.attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.state, ParallelDynEqProcessor::bandId (b, "Att"), att.slider);
    rel.attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.state, ParallelDynEqProcessor::bandId (b, "Rel"), rel.slider);
    freq.attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.state, ParallelDynEqProcessor::bandId (b, "Freq"), freq.slider);
    gain.attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.state, ParallelDynEqProcessor::bandId (b, "Gain"), gain.slider);
    q.attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.state, ParallelDynEqProcessor::bandId (b, "Q"), q.slider);
    onAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.state, ParallelDynEqProcessor::bandId (b, "On"), bandOn);
    typeAtt = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (proc.state, ParallelDynEqProcessor::bandId (b, "Type"), type);
    slopeAtt = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (proc.state, ParallelDynEqProcessor::bandId (b, "Slope"), slope);
    routeAtt = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (proc.state, ParallelDynEqProcessor::bandId (b, "Route"), route);
    for (int i = 0; i < numBands; ++i) bandButtons[(size_t) i].setToggleState (i == b, dontSendNotification);
    for (auto* k : { &freq, &gain, &q, &thr, &ratio, &range, &att, &rel }) k->slider.setColour (Slider::rotarySliderFillColourId, bandColours[b]);
    curve.repaint();
    repaint();
}

void ParallelDynEqEditor::resized()
{
    content.setBounds (0, 0, designW, designH);
    content.setTransform (AffineTransform::scale ((float) getWidth() / designW, (float) getHeight() / designH));

    auto header = Rectangle<int> (0, 0, designW, 56).reduced (16, 12);
    presets.setBounds (header.removeFromRight (220));

    auto body = Rectangle<int> (0, 56, designW, designH - 56).reduced (16, 10);
    sideArea = body.removeFromRight (170);
    body.removeFromRight (12);
    compArea = body.removeFromRight (180);
    body.removeFromRight (12);
    stripArea = body.removeFromBottom (206);
    body.removeFromBottom (8);
    curve.setBounds (body);

    auto placeKnob = [] (Knob& k, Rectangle<int> r) { k.label.setBounds (r.removeFromTop (14)); k.slider.setBounds (r); };
    auto s = sideArea.reduced (10, 8);
    s.removeFromTop (14);
    placeKnob (output, s.removeFromTop (96).reduced (24, 0));

    auto st = stripArea.reduced (10, 8);
    st.removeFromTop (14);
    auto row1 = st.removeFromTop (92), row2 = st;
    auto buttons = row1.removeFromLeft (150);
    const int bw = 46, bh = 38;
    for (int i = 0; i < numBands; ++i)
        bandButtons[(size_t) i].setBounds (buttons.getX() + (i % 3) * (bw + 4), buttons.getY() + 4 + (i / 3) * (bh + 6), bw, bh);
    row1.removeFromLeft (10);
    auto combos = row1.removeFromLeft (170);
    auto top = combos.removeFromTop (22);
    bandOn.setBounds (top.removeFromLeft (60));
    top.removeFromLeft (6);
    route.setBounds (top);
    combos.removeFromTop (4);
    type.setBounds (combos.removeFromTop (22));
    combos.removeFromTop (4);
    slope.setBounds (combos.removeFromTop (22));
    row1.removeFromLeft (10);
    const int kw = row1.getWidth() / 3;
    placeKnob (freq, row1.removeFromLeft (kw).reduced (6, 0));
    placeKnob (gain, row1.removeFromLeft (kw).reduced (6, 0));
    placeKnob (q, row1.reduced (6, 0));

    row2.removeFromTop (2);
    auto toggles = row2.removeFromLeft (110);
    dynOn.setBounds (toggles.removeFromTop (24).withSizeKeepingCentre (100, 22));
    toggles.removeFromTop (2);
    scOn.setBounds (toggles.removeFromTop (24).withSizeKeepingCentre (100, 22));
    toggles.removeFromTop (2);
    soloOn.setBounds (toggles.removeFromTop (24).withSizeKeepingCentre (100, 22));
    row2.removeFromLeft (10);
    const int dw = row2.getWidth() / 5;
    for (auto* k : { &thr, &ratio, &range, &att, &rel }) placeKnob (*k, row2.removeFromLeft (dw).reduced (6, 0));

    auto c = compArea.reduced (8, 8);
    c.removeFromTop (16);
    compOn.setBounds (c.removeFromTop (26).withSizeKeepingCentre (110, 24));
    c.removeFromTop (6);
    const int ch = 112, cw = c.getWidth() / 2;
    auto r1 = c.removeFromTop (ch), r2 = c.removeFromTop (ch), r3 = c.removeFromTop (ch);
    placeKnob (cThr, r1.removeFromLeft (cw).reduced (2, 0)); placeKnob (cRatio, r1.reduced (2, 0));
    placeKnob (cAtt, r2.removeFromLeft (cw).reduced (2, 0)); placeKnob (cRel, r2.reduced (2, 0));
    placeKnob (cMakeup, r3.removeFromLeft (cw).reduced (2, 0));
    grArea = r3.reduced (6, 20);
}

void ParallelDynEqEditor::timerCallback()
{
    auto& m = proc.meters();
    auto fall = [] (float current, float v) { return v >= current ? v : jmax (v, current - 1.5f); };
    inPeak = fall (inPeak, m.inPeakDb.load());
    outPk = fall (outPk, m.outPeakDb.load());
    const auto t = (BandType) (int) proc.state.getRawParameterValue (ParallelDynEqProcessor::bandId (selected, "Type"))->load();
    gain.slider.setEnabled (usesGain (t));
    slope.setEnabled (t == BandType::LowCut || t == BandType::HighCut);
    const bool dynOk = canBeDynamic (t);
    dynOn.setEnabled (dynOk);
    const bool dynActive = dynOk && proc.state.getRawParameterValue (ParallelDynEqProcessor::bandId (selected, "Dyn"))->load() > 0.5f;
    for (auto* k : { &thr, &ratio, &range, &att, &rel }) k->slider.setEnabled (dynActive);
    scOn.setEnabled (dynActive);
    soloOn.setEnabled (dynOk);
    const bool cOn = proc.state.getRawParameterValue ("compOn")->load() > 0.5f;
    for (auto* k : { &cThr, &cRatio, &cAtt, &cRel, &cMakeup }) k->slider.setEnabled (cOn);
    compGr = cOn ? m.compGrDb.load() : 0.0f;
    repaint (compArea);
    curve.repaint();
    repaint (sideArea);
}

void ParallelDynEqEditor::paint (Graphics& g)
{
    using namespace xazaui;
    g.fillAll (background);
    g.addTransform (content.getTransform());

    g.setColour (text); g.setFont (FontOptions (19.0f, Font::bold));
    g.drawText ("XAZA PARALLEL DYN EQ", 16, 8, 340, 24, Justification::centredLeft);
    g.setColour (green); g.setFont (FontOptions (10.0f));
    g.drawText ("XAZAINSPAIN AUDIO TECHNOLOGIES", 16, 30, 300, 14, Justification::centredLeft);
    g.setColour (panelEdge); g.drawHorizontalLine (56, 0.0f, (float) designW);

    for (auto a : { sideArea, stripArea, compArea })
    {
        g.setColour (panel); g.fillRoundedRectangle (a.toFloat(), 4.0f);
        g.setColour (panelEdge); g.drawRoundedRectangle (a.toFloat(), 4.0f, 1.0f);
    }
    g.setColour (dim); g.setFont (FontOptions (10.0f, Font::bold));
    g.drawText ("OUTPUT", sideArea.reduced (10, 6).removeFromTop (14), Justification::centredLeft);
    g.drawText ("BANDS", stripArea.reduced (10, 6).removeFromTop (14), Justification::centredLeft);
    g.drawText ("WIDEBAND COMP", compArea.reduced (10, 6).removeFromTop (14), Justification::centredLeft);
    {
        auto gr = grArea;
        g.setColour (dim); g.drawText ("GR", gr.removeFromTop (13), Justification::centredLeft);
        auto bar = gr.removeFromTop (12).toFloat();
        g.setColour (background); g.fillRect (bar);
        g.setColour (warn); g.fillRect (bar.withWidth (bar.getWidth() * jlimit (0.0f, 1.0f, -compGr / 12.0f)));
        g.setColour (text); g.setFont (FontOptions (12.0f, Font::bold));
        g.drawText (String (compGr, 1) + " dB", gr, Justification::centredLeft);
    }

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

    // dynamic gain of every band (centre = 0, left = cut, right = boost, full scale +-12 dB)
    s.removeFromTop (4);
    g.setColour (dim); g.setFont (FontOptions (10.0f, Font::bold));
    g.drawText ("DYNAMIC GAIN (+-12 dB)", s.removeFromTop (14), Justification::centredLeft);
    for (int b = 0; b < numBands; ++b)
    {
        auto row = s.removeFromTop (17).reduced (0, 3);
        const auto& m = proc.meters();
        const float o = m.offsetDb[(size_t) b].load (std::memory_order_relaxed);
        const bool dyn = proc.state.getRawParameterValue (ParallelDynEqProcessor::bandId (b, "Dyn"))->load() > 0.5f
                      && proc.state.getRawParameterValue (ParallelDynEqProcessor::bandId (b, "On"))->load() > 0.5f;
        g.setColour (bandColours[b]); g.setFont (FontOptions (10.0f, Font::bold));
        g.drawText (String (b + 1), row.removeFromLeft (12), Justification::centredLeft);
        auto bar = row.withTrimmedRight (40).toFloat();
        g.setColour (background); g.fillRect (bar);
        const float cx = bar.getCentreX(), w = jlimit (-1.0f, 1.0f, o / 12.0f) * bar.getWidth() * 0.5f;
        g.setColour (dyn ? bandColours[b] : panelEdge);
        g.fillRect (Rectangle<float> (jmin (cx, cx + w), bar.getY(), std::abs (w), bar.getHeight()));
        g.setColour (panelEdge); g.drawVerticalLine ((int) cx, bar.getY(), bar.getBottom());
        g.setColour (dyn ? text : dim); g.setFont (FontOptions (10.0f));
        g.drawText (dyn ? String (o, 1) : String ("-"), row.removeFromRight (38), Justification::centredRight);
    }
}
