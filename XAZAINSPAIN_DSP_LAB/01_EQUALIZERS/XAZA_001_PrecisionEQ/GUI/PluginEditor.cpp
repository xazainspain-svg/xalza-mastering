#include "PluginEditor.h"

using namespace juce;
using namespace xaza::eq;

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

Colour xazaui::bandColour (int b)
{
    static const uint32 c[] = { 0xff2fd67b, 0xff3fb8e8, 0xffe0b341, 0xffd46bd8, 0xffef7a4f, 0xff7f8cff, 0xff8be04f, 0xffe85d7a };
    return Colour (c[b % 8]);
}

//==============================================================================
EqGraph::EqGraph (PrecisionEqProcessor& p, std::function<void (int)> sel) : proc (p), onSelect (std::move (sel)) {}

float EqGraph::xForFreq (double f) const
{
    return (float) (std::log (f / fLo) / std::log (fHi / fLo)) * (float) getWidth();
}
double EqGraph::freqForX (float x) const { return fLo * std::pow (fHi / fLo, (double) x / jmax (1, getWidth())); }
float EqGraph::yForDb (double db) const { return (float) ((0.5 - db / (2.0 * dbRange)) * getHeight()); }
double EqGraph::dbForY (float y) const { return (0.5 - (double) y / jmax (1, getHeight())) * 2.0 * dbRange; }

Point<float> EqGraph::nodePosition (int b, const Params& p) const
{
    const auto& band = p.bands[(size_t) b];
    double db = 0.0;
    if (usesGain (band.type)) db = band.type == BandType::Tilt ? band.gainDb * 0.5 : band.gainDb;
    return { xForFreq (jlimit (fLo, fHi, band.freq)), yForDb (jlimit (-dbRange, dbRange, db)) };
}

int EqGraph::hitNode (Point<float> pt) const
{
    const auto p = proc.readParams();
    int best = -1;
    float bestD = 12.0f;
    for (int b = 0; b < numBands; ++b)
    {
        const float d = nodePosition (b, p).getDistanceFrom (pt);
        if (d < bestD) { bestD = d; best = b; }
    }
    return best;
}

void EqGraph::setParam (int b, const char* field, float value)
{
    if (auto* prm = proc.state.getParameter (PrecisionEqProcessor::pid (b, field)))
        prm->setValueNotifyingHost (prm->convertTo0to1 (value));
}

void EqGraph::mouseDown (const MouseEvent& e)
{
    dragging = hitNode (e.position);
    if (dragging < 0) return;
    onSelect (dragging);
    for (const char* f : { "freq", "gain", "on" })
        if (auto* prm = proc.state.getParameter (PrecisionEqProcessor::pid (dragging, f))) prm->beginChangeGesture();
    setParam (dragging, "on", 1.0f);
}

void EqGraph::mouseDrag (const MouseEvent& e)
{
    if (dragging < 0) return;
    const auto p = proc.readParams();
    setParam (dragging, "freq", (float) jlimit (fLo, fHi, freqForX (e.position.x)));
    const auto t = p.bands[(size_t) dragging].type;
    if (usesGain (t))
    {
        const double db = jlimit (-dbRange, dbRange, dbForY (e.position.y));
        setParam (dragging, "gain", (float) (t == BandType::Tilt ? 2.0 * db : db));
    }
}

void EqGraph::mouseUp (const MouseEvent&)
{
    if (dragging >= 0)
        for (const char* f : { "freq", "gain", "on" })
            if (auto* prm = proc.state.getParameter (PrecisionEqProcessor::pid (dragging, f))) prm->endChangeGesture();
    dragging = -1;
}

void EqGraph::mouseDoubleClick (const MouseEvent& e)
{
    const int b = hitNode (e.position);
    if (b < 0) return;
    if (auto* prm = proc.state.getParameter (PrecisionEqProcessor::pid (b, "on")))
    {
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (prm->getValue() > 0.5f ? 0.0f : 1.0f);
        prm->endChangeGesture();
    }
}

void EqGraph::mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& w)
{
    const int b = hitNode (e.position) >= 0 ? hitNode (e.position) : selected;
    if (auto* prm = proc.state.getParameter (PrecisionEqProcessor::pid (b, "q")))
    {
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (jlimit (0.0f, 1.0f, prm->getValue() + w.deltaY * 0.05f));
        prm->endChangeGesture();
    }
}

void EqGraph::paint (Graphics& g)
{
    using namespace xazaui;
    const auto r = getLocalBounds().toFloat();
    g.setColour (panel); g.fillRoundedRectangle (r, 4.0f);

    // grid
    g.setFont (FontOptions (10.0f));
    for (double f : { 30.0, 50.0, 100.0, 200.0, 300.0, 500.0, 1000.0, 2000.0, 3000.0, 5000.0, 10000.0, 20000.0 })
    {
        const float x = xForFreq (f);
        g.setColour (panelEdge); g.drawVerticalLine ((int) x, 0.0f, r.getHeight());
        g.setColour (dim.withAlpha (0.7f));
        g.drawText (f >= 1000.0 ? String ((int) (f / 1000.0)) + "k" : String ((int) f), (int) x + 3, (int) r.getHeight() - 14, 40, 12, Justification::left);
    }
    for (double db = -dbRange; db <= dbRange; db += 6.0)
    {
        const float y = yForDb (db);
        g.setColour (std::abs (db) < 0.01 ? dim.withAlpha (0.5f) : panelEdge); g.drawHorizontalLine ((int) y, 0.0f, r.getWidth());
        g.setColour (dim.withAlpha (0.7f));
        g.drawText ((db > 0 ? "+" : "") + String ((int) db), 4, (int) y - 12, 30, 12, Justification::left);
    }

    // analyser (post EQ, -90..0 dBFS over the full height)
    if (showAnalyser && spectrum.size() > 1)
    {
        Path sp;
        const int n = (int) spectrum.size();
        for (int i = 0; i < n; ++i)
        {
            const float x = r.getWidth() * (float) i / (float) (n - 1);
            const float y = jmap (jlimit (-90.0f, 0.0f, spectrum[(size_t) i]), -90.0f, 0.0f, r.getHeight(), 0.0f);
            if (i == 0) sp.startNewSubPath (x, r.getHeight()), sp.lineTo (x, y); else sp.lineTo (x, y);
        }
        sp.lineTo (r.getWidth(), r.getHeight()); sp.closeSubPath();
        g.setColour (dim.withAlpha (0.18f)); g.fillPath (sp);
    }

    const auto p = proc.readParams();
    const double fs = proc.currentSampleRate();
    const int cols = jmax (2, getWidth());

    // per-band curves (thin, band colour)
    for (int b = 0; b < numBands; ++b)
    {
        if (! p.bands[(size_t) b].on) continue;
        Params single; single.bands[(size_t) b] = p.bands[(size_t) b]; single.bands[(size_t) b].route = Route::Stereo;
        Path bp;
        for (int i = 0; i < cols; i += 2)
        {
            const double f = freqForX ((float) i);
            const float y = yForDb (jlimit (-dbRange - 6.0, dbRange + 6.0, f < 0.5 * fs ? responseDb (single, fs, f) : 0.0));
            if (i == 0) bp.startNewSubPath ((float) i, y); else bp.lineTo ((float) i, y);
        }
        g.setColour (bandColour (b).withAlpha (b == selected ? 0.75f : 0.35f));
        g.strokePath (bp, PathStrokeType (1.2f));
    }

    // total curves: main path (stereo + mid + left bands) and, if used, side / right paths
    bool anySide = false, anyRight = false;
    for (const auto& b : p.bands) { anySide |= b.on && b.route == Route::Side; anyRight |= b.on && b.route == Route::Right; }
    auto total = [&] (int which, Colour c, float thickness)
    {
        Path tp;
        for (int i = 0; i < cols; ++i)
        {
            const double f = freqForX ((float) i);
            const float y = yForDb (jlimit (-dbRange - 6.0, dbRange + 6.0, f < 0.5 * fs ? responseDb (p, fs, f, which) : responseDb (p, fs, 0.499 * fs, which)));
            if (i == 0) tp.startNewSubPath ((float) i, y); else tp.lineTo ((float) i, y);
        }
        g.setColour (c); g.strokePath (tp, PathStrokeType (thickness));
    };
    if (anySide) total (4, warn.withAlpha (0.9f), 1.6f);
    if (anyRight) total (2, Colour (0xff3fb8e8).withAlpha (0.9f), 1.6f);
    total (0, green, 2.4f);
    if (fs * 0.5 < fHi)   // shade above Nyquist
    {
        const float xn = xForFreq (fs * 0.5);
        g.setColour (background.withAlpha (0.6f)); g.fillRect (xn, 0.0f, r.getWidth() - xn, r.getHeight());
    }

    // nodes
    for (int b = 0; b < numBands; ++b)
    {
        const auto pos = nodePosition (b, p);
        const bool on = p.bands[(size_t) b].on;
        const auto c = bandColour (b);
        const float rad = b == selected ? 9.0f : 7.5f;
        const auto box = Rectangle<float> (rad * 2, rad * 2).withCentre (pos);
        g.setColour (on ? c : panel); g.fillEllipse (box);
        g.setColour (b == selected ? text : (on ? background : c.withAlpha (0.6f))); g.drawEllipse (box, 1.5f);
        g.setColour (on ? background : c.withAlpha (0.8f)); g.setFont (FontOptions (10.0f, Font::bold));
        g.drawText (String (b + 1), Rectangle<float> (rad * 2, rad * 2).withCentre (pos), Justification::centred);
    }

    g.setColour (panelEdge); g.drawRoundedRectangle (r, 4.0f, 1.0f);
    g.setColour (dim); g.setFont (FontOptions (10.0f));
    String legend = "curve = exact digital response";
    if (anySide) legend += "   side path (amber)";
    if (anyRight) legend += "   right path (blue)";
    g.drawText (legend, r.reduced (8.0f, 4.0f).toNearestInt(), Justification::topRight);
}

//==============================================================================
PrecisionEqEditor::PrecisionEqEditor (PrecisionEqProcessor& p)
    : AudioProcessorEditor (p), proc (p), graph (p, [this] (int b) { selectBand (b); })
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);
    content.addAndMakeVisible (graph);
    for (int b = 0; b < numBands; ++b)
    {
        auto& t = bandTabs[(size_t) b];
        t.setButtonText (String (b + 1));
        t.setClickingTogglesState (false);
        t.setColour (TextButton::buttonColourId, xazaui::panel);
        t.setColour (TextButton::buttonOnColourId, xazaui::bandColour (b).withAlpha (0.8f));
        t.setColour (TextButton::textColourOffId, xazaui::text);
        t.setColour (TextButton::textColourOnId, xazaui::background);
        t.onClick = [this, b] { selectBand (b); };
        content.addAndMakeVisible (t);
    }
    StringArray types, slopes, routes;
    for (int t = 0; t < 7; ++t) types.add (typeName ((BandType) t));
    for (int s : slopesDbPerOct) slopes.add (String (s) + " dB/oct");
    for (int r = 0; r < 5; ++r) routes.add (routeName ((Route) r));
    type.addItemList (types, 1); slope.addItemList (slopes, 1); route.addItemList (routes, 1);
    for (auto* c : { &type, &slope, &route, &presets }) content.addAndMakeVisible (*c);
    for (auto* t : { &bandOn, &autoGain, &analyser }) content.addAndMakeVisible (*t);
    setupKnob (freq, "FREQUENCY");
    setupKnob (gain, "GAIN");
    setupKnob (q, "Q");
    setupKnob (output, "OUTPUT");
    outAtt = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.state, "output", output.slider);
    autoAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.state, "autogain", autoGain);
    analyser.setToggleState (true, dontSendNotification);
    analyser.onClick = [this] { graph.showAnalyser = analyser.getToggleState(); };

    int id = 1;
    for (const auto& fp : PrecisionEqProcessor::factoryPresets()) presets.addItem (fp.name, id++);
    presets.setTextWhenNothingSelected ("Factory presets");
    presets.onChange = [this] { proc.applyFactoryPreset (presets.getSelectedId() - 1); };

    window.resize ((size_t) fftSize);
    for (int i = 0; i < fftSize; ++i) window[(size_t) i] = 0.5f - 0.5f * std::cos (MathConstants<float>::twoPi * (float) i / (float) fftSize);
    selectBand (0);

    setResizable (true, true);
    setResizeLimits (designW * 6 / 10, designH * 6 / 10, designW * 2, designH * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) designW / designH);
    setSize (designW, designH);
    startTimerHz (30);
}

PrecisionEqEditor::~PrecisionEqEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void PrecisionEqEditor::setupKnob (Knob& k, const char* name)
{
    k.slider.setTextBoxStyle (Slider::TextBoxBelow, false, 90, 18);
    k.label.setText (name, dontSendNotification);
    k.label.setJustificationType (Justification::centred);
    k.label.setFont (FontOptions (11.0f, Font::bold));
    content.addAndMakeVisible (k.slider);
    content.addAndMakeVisible (k.label);
}

void PrecisionEqEditor::selectBand (int b)
{
    selected = jlimit (0, numBands - 1, b);
    auto& s = proc.state;
    // attachments are rebuilt for the selected band (old ones first, so no control drives two parameters)
    onAtt.reset(); typeAtt.reset(); slopeAtt.reset(); routeAtt.reset();
    freq.attachment.reset(); gain.attachment.reset(); q.attachment.reset();
    onAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (s, PrecisionEqProcessor::pid (selected, "on"), bandOn);
    typeAtt = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (s, PrecisionEqProcessor::pid (selected, "type"), type);
    slopeAtt = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (s, PrecisionEqProcessor::pid (selected, "slope"), slope);
    routeAtt = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (s, PrecisionEqProcessor::pid (selected, "route"), route);
    freq.attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (s, PrecisionEqProcessor::pid (selected, "freq"), freq.slider);
    gain.attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (s, PrecisionEqProcessor::pid (selected, "gain"), gain.slider);
    q.attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (s, PrecisionEqProcessor::pid (selected, "q"), q.slider);
    for (int i = 0; i < numBands; ++i) bandTabs[(size_t) i].setToggleState (i == selected, dontSendNotification);
    graph.setSelected (selected);
    repaint();
}

void PrecisionEqEditor::resized()
{
    content.setBounds (0, 0, designW, designH);
    content.setTransform (AffineTransform::scale ((float) getWidth() / designW, (float) getHeight() / designH));

    auto header = Rectangle<int> (0, 0, designW, 56).reduced (16, 13);
    presets.setBounds (header.removeFromRight (200));
    header.removeFromRight (10);
    analyser.setBounds (header.removeFromRight (96));
    header.removeFromRight (6);
    autoGain.setBounds (header.removeFromRight (100));

    auto body = Rectangle<int> (0, 56, designW, designH - 56).reduced (16, 10);
    controlArea = body.removeFromBottom (150);
    body.removeFromBottom (10);
    meterArea = body.removeFromRight (44);
    body.removeFromRight (10);
    graphArea = body;
    graph.setBounds (graphArea);

    auto c = controlArea.reduced (10, 8);
    auto tabs = c.removeFromLeft (210);
    auto tabRow1 = tabs.removeFromTop (34), tabRow2 = tabs.removeFromTop (34);
    for (int b = 0; b < numBands; ++b)
        bandTabs[(size_t) b].setBounds ((b < 4 ? tabRow1 : tabRow2).withWidth (48).translated ((b % 4) * 52, 0).reduced (0, 3));
    tabs.removeFromTop (8);
    bandOn.setBounds (tabs.removeFromTop (30).withWidth (100));
    c.removeFromLeft (10);
    auto combos = c.removeFromLeft (170);
    type.setBounds (combos.removeFromTop (30).reduced (0, 2)); combos.removeFromTop (8);
    slope.setBounds (combos.removeFromTop (30).reduced (0, 2)); combos.removeFromTop (8);
    route.setBounds (combos.removeFromTop (30).reduced (0, 2));
    c.removeFromLeft (16);
    auto placeKnob = [] (Knob& k, Rectangle<int> r) { k.label.setBounds (r.removeFromTop (16)); k.slider.setBounds (r); };
    placeKnob (freq, c.removeFromLeft (120));
    placeKnob (gain, c.removeFromLeft (120));
    placeKnob (q, c.removeFromLeft (120));
    c.removeFromLeft (20);
    placeKnob (output, c.removeFromLeft (120));
}

void PrecisionEqEditor::updateAnalyser()
{
    auto& fifo = proc.analyserFifo;
    const int ready = fifo.getNumReady();
    if (ready <= 0) return;
    const auto scope = fifo.read (ready);
    auto take = [&] (int start, int size)
    {
        for (int i = 0; i < size; ++i) { ring[(size_t) ringPos] = proc.analyserBuffer[(size_t) (start + i)]; ringPos = (ringPos + 1) % fftSize; }
    };
    take (scope.startIndex1, scope.blockSize1);
    take (scope.startIndex2, scope.blockSize2);

    std::fill (fftData.begin(), fftData.end(), 0.0f);
    for (int i = 0; i < fftSize; ++i) fftData[(size_t) i] = ring[(size_t) ((ringPos + i) % fftSize)] * window[(size_t) i];
    fft.performFrequencyOnlyForwardTransform (fftData.data());

    const int cols = 220;
    const double fs = proc.currentSampleRate();
    if ((int) smoothedDb.size() != cols) smoothedDb.assign ((size_t) cols, -120.0f);
    const float norm = 2.0f / (0.5f * (float) fftSize);   // Hann coherent gain 0.5: a full-scale sine reads 0 dBFS
    for (int i = 0; i < cols; ++i)
    {
        const double f0 = EqGraph::fLo * std::pow (EqGraph::fHi / EqGraph::fLo, (double) i / cols);
        const double f1 = EqGraph::fLo * std::pow (EqGraph::fHi / EqGraph::fLo, (double) (i + 1) / cols);
        int k0 = (int) (f0 / fs * fftSize), k1 = jmax (k0 + 1, (int) (f1 / fs * fftSize));
        float m = 0.0f;
        for (int k = k0; k < jmin (k1, fftSize / 2); ++k) m = jmax (m, fftData[(size_t) k]);
        const float db = Decibels::gainToDecibels (m * norm, -120.0f);
        auto& s = smoothedDb[(size_t) i];
        s = db > s ? db : s - 1.2f;   // fast attack, ~36 dB/s release
    }
    graph.setSpectrum (smoothedDb);
}

void PrecisionEqEditor::timerCallback()
{
    auto fall = [] (float current, float v) { return v >= current ? v : jmax (v, current - 1.5f); };
    inPeak = fall (inPeak, proc.meters().inPeakDb.load());
    outPeak = fall (outPeak, proc.meters().outPeakDb.load());
    if (analyser.getToggleState()) updateAnalyser();
    graph.repaint();
    repaint (meterArea);
    // dim controls the selected band type does not use
    const auto p = proc.readParams().bands[(size_t) selected];
    gain.slider.setEnabled (usesGain (p.type));
    q.slider.setEnabled (usesQ (p.type, p.slope));
    slope.setEnabled (p.type == BandType::LowCut || p.type == BandType::HighCut);
    for (int b = 0; b < numBands; ++b)
        bandTabs[(size_t) b].setColour (TextButton::buttonColourId,
                                        proc.readParams().bands[(size_t) b].on ? xazaui::bandColour (b).withAlpha (0.35f) : xazaui::panel);
}

void PrecisionEqEditor::paint (Graphics& g)
{
    using namespace xazaui;
    g.fillAll (background);
    g.addTransform (content.getTransform());

    g.setColour (text); g.setFont (FontOptions (19.0f, Font::bold));
    g.drawText ("XAZA PRECISION EQ", 16, 8, 300, 24, Justification::centredLeft);
    g.setColour (green); g.setFont (FontOptions (10.0f));
    g.drawText ("XAZAINSPAIN AUDIO TECHNOLOGIES", 16, 30, 300, 14, Justification::centredLeft);
    g.setColour (dim);
    g.drawText ("MINIMUM PHASE  |  ZERO LATENCY  |  ANALOG-MATCHED", 320, 18, 300, 20, Justification::centredLeft);
    g.setColour (panelEdge); g.drawHorizontalLine (56, 0.0f, (float) designW);

    auto ca = controlArea.toFloat();
    g.setColour (panel); g.fillRoundedRectangle (ca, 4.0f);
    g.setColour (panelEdge); g.drawRoundedRectangle (ca, 4.0f, 1.0f);
    g.setColour (bandColour (selected)); g.fillRect (ca.getX(), ca.getY() + 6.0f, 3.0f, ca.getHeight() - 12.0f);

    // peak meters (in / out)
    auto ma = meterArea.toFloat();
    g.setColour (panel); g.fillRoundedRectangle (ma, 4.0f);
    g.setColour (panelEdge); g.drawRoundedRectangle (ma, 4.0f, 1.0f);
    auto bar = [&] (Rectangle<float> r, float db)
    {
        g.setColour (background); g.fillRect (r);
        const float n = jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f);
        g.setColour (db > -0.1f ? warn : green);
        g.fillRect (r.withTop (r.getBottom() - n * r.getHeight()));
    };
    auto inner = ma.reduced (6.0f, 22.0f);
    bar (inner.removeFromLeft (inner.getWidth() * 0.5f - 2.0f), inPeak);
    inner.removeFromLeft (4.0f);
    bar (inner, outPeak);
    g.setColour (dim); g.setFont (FontOptions (9.0f));
    g.drawText ("IN OUT", ma.withHeight (18.0f).toNearestInt(), Justification::centred);
    g.drawText (outPeak <= -119.0f ? String ("-inf") : String (outPeak, 1), ma.withTop (ma.getBottom() - 18.0f).toNearestInt(), Justification::centred);
    if (proc.readParams().autoGain)
    {
        g.setColour (dim); g.setFont (FontOptions (10.0f));
        g.drawText ("auto gain " + String (proc.meters().autoGainDb.load(), 2) + " dB", 640, 38, 200, 14, Justification::centredLeft);
    }
}
