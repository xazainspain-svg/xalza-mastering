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

void LookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float start, float end, Slider& slider)
{
    const auto accent = xazaui::green.withMultipliedAlpha (slider.isEnabled() ? 1.0f : 0.3f);
    const auto ink = xazaui::text.withMultipliedAlpha (slider.isEnabled() ? 1.0f : 0.3f);
    const auto bounds = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (6.0f);
    const float r = jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto c = bounds.getCentre();
    const float angle = start + pos * (end - start);
    Path track; track.addCentredArc (c.x, c.y, r - 3, r - 3, 0, start, end, true);
    g.setColour (panelEdge); g.strokePath (track, PathStrokeType (4.0f, PathStrokeType::curved, PathStrokeType::rounded));
    Path value; value.addCentredArc (c.x, c.y, r - 3, r - 3, 0, start, angle, true);
    g.setColour (accent); g.strokePath (value, PathStrokeType (4.0f, PathStrokeType::curved, PathStrokeType::rounded));
    g.setColour (panel.brighter (0.08f)); g.fillEllipse (Rectangle<float> (r * 1.3f, r * 1.3f).withCentre (c));
    g.setColour (panelEdge); g.drawEllipse (Rectangle<float> (r * 1.3f, r * 1.3f).withCentre (c), 1.0f);
    const Point<float> tip = c.getPointOnCircumference (r * 0.6f, angle), base = c.getPointOnCircumference (r * 0.25f, angle);
    g.setColour (ink); g.drawLine ({ base, tip }, 2.0f);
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
    if (band.resonance) db = -std::abs (band.rangeDb);   // resonance node: its depth, drawn downwards
    else if (usesGain (band.type)) db = band.type == BandType::Tilt ? band.gainDb * 0.5 : band.gainDb;
    return { xForFreq (jlimit (fLo, fHi, band.freq)), yForDb (jlimit (-dbRange, dbRange, db)) };
}

Params EqGraph::liveParams() const
{
    auto p = proc.readParams();
    for (int b = 0; b < numBands; ++b)
        if (p.bands[(size_t) b].on && p.bands[(size_t) b].track && proc.meters().pitchHz.load() > 0.0f)
            p.bands[(size_t) b].freq = proc.meters().bandFreqHz[(size_t) b].load();
    return p;
}

int EqGraph::hitNode (Point<float> pt) const
{
    const auto p = liveParams();
    int best = -1;
    float bestD = 12.0f;
    for (int b = 0; b < numBands; ++b)
    {
        if (! p.bands[(size_t) b].on && b != selected) continue;   // only bands that exist are on the graph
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
    if (auto* ed = findParentComponentOfClass<AudioProcessorEditor>()) ed->grabKeyboardFocus();
    dragging = hitNode (e.position);
    if (dragging < 0) { if (! e.mods.isPopupMenu()) onSelect (-1); return; }   // click on empty space closes the band panel
    onSelect (dragging);
    if (e.mods.isPopupMenu()) { showBandMenu (dragging); dragging = -1; return; }
    for (const char* f : { "freq", "gain", "range", "on" })
        if (auto* prm = proc.state.getParameter (PrecisionEqProcessor::pid (dragging, f))) prm->beginChangeGesture();
    setParam (dragging, "on", 1.0f);
    const auto band = proc.readParams().bands[(size_t) dragging];
    dragStart = e.position; dragFreq0 = band.freq; dragGain0 = band.resonance ? -std::abs (band.rangeDb) : band.gainDb;
    setMouseCursor (MouseCursor::DraggingHandCursor);
}

void EqGraph::mouseMove (const MouseEvent& e)
{
    const int h = hitNode (e.position);
    if (h != hover) { hover = h; repaint(); }
    setMouseCursor (h >= 0 ? MouseCursor::PointingHandCursor : MouseCursor::CrosshairCursor);
}

void EqGraph::mouseExit (const MouseEvent&) { hover = -1; repaint(); }

void EqGraph::mouseDrag (const MouseEvent& e)
{
    if (dragging < 0) return;
    const auto p = proc.readParams();
    // relative drag from where the node was grabbed; Shift = fine (1/10)
    const float k = e.mods.isShiftDown() ? 0.1f : 1.0f;
    const auto d = (e.position - dragStart) * k;
    if (! p.bands[(size_t) dragging].track)   // tracked bands: frequency comes from the pitch
        setParam (dragging, "freq", (float) jlimit (fLo, fHi, freqForX (xForFreq (dragFreq0) + d.x)));
    const auto t = p.bands[(size_t) dragging].type;
    if (p.bands[(size_t) dragging].resonance)   // vertical = depth (down = more)
        setParam (dragging, "range", (float) jlimit (-24.0, 0.0, dbForY (yForDb (dragGain0) + d.y)));
    else if (usesGain (t))
    {
        const double g0 = t == BandType::Tilt ? 0.5 * dragGain0 : dragGain0;
        const double db = jlimit (-dbRange, dbRange, dbForY (yForDb (g0) + d.y));
        setParam (dragging, "gain", (float) (t == BandType::Tilt ? 2.0 * db : db));
    }
}

void EqGraph::mouseUp (const MouseEvent&)
{
    if (dragging >= 0)
        for (const char* f : { "freq", "gain", "range", "on" })
            if (auto* prm = proc.state.getParameter (PrecisionEqProcessor::pid (dragging, f))) prm->endChangeGesture();
    dragging = -1;
    setMouseCursor (MouseCursor::PointingHandCursor);
}

void EqGraph::mouseDoubleClick (const MouseEvent& e)
{
    const int b = hitNode (e.position);
    if (b < 0) createBand (e.position);   // double click on empty space: new band
    else { onSelect (-1); deleteBand (b); }   // double click on a node: remove it
}

void EqGraph::createBand (Point<float> pt)
{
    const auto p = proc.readParams();
    int free = -1;
    for (int b = 0; b < numBands && free < 0; ++b)
        if (! p.bands[(size_t) b].on) free = b;
    if (free < 0) return;   // all 24 bands in use
    auto set = [&] (const char* field, float v)
    {
        if (auto* prm = proc.state.getParameter (PrecisionEqProcessor::pid (free, field)))
        { prm->beginChangeGesture(); prm->setValueNotifyingHost (prm->convertTo0to1 (v)); prm->endChangeGesture(); }
    };
    const double f = jlimit (fLo, fHi, freqForX (pt.x));
    BandType t = BandType::Bell;
    if (f < 40.0) t = BandType::LowCut; else if (f > 15000.0) t = BandType::HighCut;
    set ("type", (float) (int) t);
    set ("freq", (float) f);
    set ("gain", t == BandType::Bell ? (float) jlimit (-dbRange, dbRange, dbForY (pt.y)) : 0.0f);
    set ("q", 1.0f);
    set ("route", 0.0f);
    set ("dyn", 0.0f);
    set ("on", 1.0f);
    onSelect (free);
}

void EqGraph::deleteBand (int b)
{
    // a deleted band goes back to its defaults and off
    for (auto* prm : proc.getParameters())
        if (auto* rp = dynamic_cast<RangedAudioParameter*> (prm); rp != nullptr && rp->getParameterID().startsWith (PrecisionEqProcessor::pid (b, "")))
        { rp->beginChangeGesture(); rp->setValueNotifyingHost (rp->getDefaultValue()); rp->endChangeGesture(); }
    repaint();
}

void EqGraph::showBandMenu (int b)
{
    const auto band = proc.readParams().bands[(size_t) b];
    PopupMenu m, types, routes;
    for (int t = 0; t < 7; ++t) types.addItem (100 + t, typeName ((BandType) t), true, (int) band.type == t);
    for (int r = 0; r < 5; ++r) routes.addItem (200 + r, routeName ((Route) r), true, (int) band.route == r);
    m.addSectionHeader ("Band " + String (b + 1));
    m.addSubMenu ("Type", types);
    m.addSubMenu ("Route", routes);
    m.addItem (2, "Dynamic", usesGain (band.type) && ! band.resonance, band.dynamic);
    m.addItem (4, "Resonance (spectral)", true, band.resonance);
    m.addItem (5, "Track pitch", true, band.track);
    m.addItem (3, band.on ? "Bypass band" : "Enable band");
    m.addSeparator();
    m.addItem (1, "Delete band");
    m.showMenuAsync (PopupMenu::Options(), [this, b, band] (int r)
    {
        auto set = [&] (const char* field, float v)
        {
            if (auto* prm = proc.state.getParameter (PrecisionEqProcessor::pid (b, field)))
            { prm->beginChangeGesture(); prm->setValueNotifyingHost (prm->convertTo0to1 (v)); prm->endChangeGesture(); }
        };
        if (r == 1) deleteBand (b);
        else if (r == 2) set ("dyn", band.dynamic ? 0.0f : 1.0f);
        else if (r == 4) set ("reso", band.resonance ? 0.0f : 1.0f);
        else if (r == 5) set ("track", band.track ? 0.0f : 1.0f);
        else if (r == 3) set ("on", band.on ? 0.0f : 1.0f);
        else if (r >= 100 && r < 107) set ("type", (float) (r - 100));
        else if (r >= 200 && r < 205) set ("route", (float) (r - 200));
    });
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

    const auto p = liveParams();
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
    // live curve including the current dynamic gain of every dynamic band
    bool anyDyn = false;
    Params live = p;
    for (int b = 0; b < numBands; ++b)
        if (p.bands[(size_t) b].on && p.bands[(size_t) b].dynamic && ! p.bands[(size_t) b].resonance && usesGain (p.bands[(size_t) b].type))
        {
            anyDyn = true;
            live.bands[(size_t) b].gainDb += proc.meters().dynamicDb[(size_t) b].load();
        }
    if (anyDyn)
    {
        Path lp;
        for (int i = 0; i < cols; i += 2)
        {
            const double f = freqForX ((float) i);
            const float y = yForDb (jlimit (-dbRange - 6.0, dbRange + 6.0, responseDb (live, fs, jmin (f, 0.499 * fs), 0)));
            if (i == 0) lp.startNewSubPath ((float) i, y); else lp.lineTo ((float) i, y);
        }
        g.setColour (text.withAlpha (0.8f)); g.strokePath (lp, PathStrokeType (1.4f));
    }
    // resonance mode: live spectral reduction, drawn down from the 0 dB line
    bool anyReso = false;
    for (const auto& band : p.bands) anyReso = anyReso || (band.on && band.resonance);
    if (anyReso)
    {
        const auto& rs = proc.resonance();
        Path rp;
        const float y0 = yForDb (0.0);
        rp.startNewSubPath (xForFreq (resoCurveFreq (0)), y0);
        for (int i = 0; i < resoCurvePoints; ++i)
        {
            const double f = resoCurveFreq (i);
            if (f >= 0.5 * fs) break;
            rp.lineTo (xForFreq (f), yForDb (jlimit (-dbRange, 0.0, (double) rs.curveDb[(size_t) i].load())));
        }
        rp.lineTo (rp.getCurrentPosition().x, y0);
        rp.closeSubPath();
        float deepest = 0.0f;
        for (const auto& v : rs.curveDb) deepest = jmin (deepest, v.load());
        if (deepest < -0.05f)   // nothing is drawn while no resonance is being reduced
        {
            g.setColour (Colour (0xffe0533d).withAlpha (0.35f)); g.fillPath (rp);
            g.setColour (Colour (0xffe0533d).withAlpha (0.9f)); g.strokePath (rp, PathStrokeType (1.2f));
        }
    }
    if (anySide) total (4, warn.withAlpha (0.9f), 1.6f);
    if (anyRight) total (2, Colour (0xff3fb8e8).withAlpha (0.9f), 1.6f);
    total (0, green, 2.4f);
    if (fs * 0.5 < fHi)   // shade above Nyquist
    {
        const float xn = xForFreq (fs * 0.5);
        g.setColour (background.withAlpha (0.6f)); g.fillRect (xn, 0.0f, r.getWidth() - xn, r.getHeight());
    }

    // nodes (existing bands, plus the selected one so it can be switched on)
    for (int b = 0; b < numBands; ++b)
    {
        const bool on = p.bands[(size_t) b].on;
        if (! on && b != selected) continue;
        const auto pos = nodePosition (b, p);
        if (on && (p.bands[(size_t) b].resonance || (p.bands[(size_t) b].dynamic && usesGain (p.bands[(size_t) b].type))))
        {
            // dynamic gain: a line from the static node to where the gain is right now
            const float now = proc.meters().dynamicDb[(size_t) b].load();
            const auto livePos = Point<float> (pos.x, yForDb (jlimit (-dbRange, dbRange, (double) ((p.bands[(size_t) b].resonance ? 0.0 : p.bands[(size_t) b].gainDb) + now))));
            g.setColour (bandColour (b)); g.drawLine ({ pos, livePos }, 3.0f);
            g.drawEllipse (Rectangle<float> (8.0f, 8.0f).withCentre (livePos), 1.5f);
        }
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
    String legend = "double-click: add / remove   drag: move (Shift = fine)   wheel: Q   right-click: options   Esc: close   Del: remove";
    if (anyDyn) legend += "   white: live dynamic curve";
    if (anyReso) legend += "   red: live resonance reduction";
    bool anyTrack = false;
    for (const auto& band : p.bands) anyTrack = anyTrack || (band.on && band.track);
    if (anyTrack)
    {
        const float hz = proc.meters().pitchHz.load();
        const bool voiced = proc.meters().pitchVoiced.load();
        String t = "PITCH  ";
        if (hz > 0.0f)
        {
            static const char* names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
            const double midi = 69.0 + 12.0 * std::log2 (hz / 440.0);
            const int nn = (int) std::lround (midi);
            const int cents = (int) std::lround (100.0 * (midi - nn));
            t << String (hz, 1) << " Hz  " << names[((nn % 12) + 12) % 12] << String (nn / 12 - 1)
              << (cents >= 0 ? "  +" : "  ") << String (cents) << " ct" << (voiced ? "" : "  (held)");
        }
        else t << "--";
        g.setColour (voiced ? green : dim); g.setFont (FontOptions (13.0f, Font::bold));
        g.drawText (t, r.reduced (10.0f, 22.0f).toNearestInt(), Justification::bottomLeft);
    }
    if (anySide) legend += "   side path (amber)";
    if (anyRight) legend += "   right path (blue)";
    g.drawText (legend, r.reduced (8.0f, 4.0f).toNearestInt(), Justification::topRight);

    // empty state: say how to start
    bool anyOn = false;
    for (const auto& band : p.bands) anyOn = anyOn || band.on;
    if (! anyOn)
    {
        g.setColour (text.withAlpha (0.75f)); g.setFont (FontOptions (20.0f, Font::bold));
        g.drawText ("Double-click anywhere to add a band", r.withTrimmedBottom (r.getHeight() * 0.35f).toNearestInt(), Justification::centredBottom);
        g.setColour (dim); g.setFont (FontOptions (13.0f));
        g.drawText ("+ SMOOTH (bottom left) tames resonances over the whole spectrum,  or pick a factory preset", r.withTrimmedTop (r.getHeight() * 0.68f).toNearestInt(), Justification::centredTop);
    }

    // info bubble for the node under the mouse (or being dragged)
    const int info = dragging >= 0 ? dragging : hover;
    if (info >= 0 && info < numBands)
    {
        const auto& band = p.bands[(size_t) info];
        auto hzText = [] (double f) { return f >= 1000.0 ? String (f / 1000.0, 2) + " kHz" : String (f, 1) + " Hz"; };
        String t1 = String (info + 1) + "  " + typeName (band.type) + "  " + hzText (band.freq);
        if (usesGain (band.type) && ! band.resonance) t1 << "  " << (band.gainDb >= 0 ? "+" : "") << String (band.gainDb, 1) << " dB";
        if (usesQ (band.type, band.slope)) t1 << "  Q " << String (band.q, 2);
        String t2;
        if (band.resonance) t2 << "RESONANCE  ";
        else if (band.dynamic && usesGain (band.type)) t2 << "DYNAMIC  ";
        if (band.track) t2 << "TRACK " << (band.harmonic == 1 ? String ("f0") : String (band.harmonic) + " x f0") << "  ";
        if (band.route != Route::Stereo) t2 << routeName (band.route);
        const auto pos = nodePosition (info, p);
        const float w = 250.0f, h = t2.isEmpty() ? 24.0f : 40.0f;
        auto box = Rectangle<float> (w, h).withPosition (pos.x + 14.0f, pos.y - h - 10.0f);
        if (box.getRight() > r.getRight() - 4.0f) box.setX (pos.x - w - 14.0f);
        if (box.getY() < r.getY() + 20.0f) box.setY (pos.y + 14.0f);
        g.setColour (background.withAlpha (0.92f)); g.fillRoundedRectangle (box, 4.0f);
        g.setColour (bandColour (info)); g.drawRoundedRectangle (box, 4.0f, 1.2f);
        g.setColour (text); g.setFont (FontOptions (12.5f, Font::bold));
        g.drawText (t1, box.reduced (8.0f, 4.0f).removeFromTop (16.0f).toNearestInt(), Justification::centredLeft);
        if (t2.isNotEmpty())
        {
            g.setColour (green); g.setFont (FontOptions (11.0f, Font::bold));
            g.drawText (t2, box.reduced (8.0f, 4.0f).removeFromBottom (16.0f).toNearestInt(), Justification::centredLeft);
        }
    }
}

//==============================================================================
PrecisionEqEditor::PrecisionEqEditor (PrecisionEqProcessor& p)
    : AudioProcessorEditor (p), proc (p), graph (p, [this] (int b) { selectBand (b); })
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);
    content.addAndMakeVisible (graph);
    content.addChildComponent (panel);
    setWantsKeyboardFocus (true);

    // ---- floating band panel
    StringArray types, slopes, routes;
    for (int t = 0; t < 7; ++t) types.add (typeName ((BandType) t));
    for (int s : slopesDbPerOct) slopes.add (String (s) + " dB/oct");
    for (int r = 0; r < 5; ++r) routes.add (routeName ((Route) r));
    type.addItemList (types, 1); slope.addItemList (slopes, 1); route.addItemList (routes, 1);
    for (auto* c : { &type, &slope, &route }) panel.addAndMakeVisible (*c);
    for (auto* t : { &bandOn, &bandTrack }) panel.addAndMakeVisible (*t);
    int m = 0;
    for (auto* mb : { &modeStatic, &modeDyn, &modeReso })
    {
        mb->setClickingTogglesState (false);
        mb->setColour (TextButton::buttonColourId, xazaui::background);
        mb->setColour (TextButton::buttonOnColourId, xazaui::greenDim);
        mb->setColour (TextButton::textColourOffId, xazaui::dim);
        mb->setColour (TextButton::textColourOnId, xazaui::text);
        mb->onClick = [this, m] { setMode (m); };
        panel.addAndMakeVisible (*mb);
        ++m;
    }
    for (auto* b : { &closeBand, &deleteBand })
    {
        b->setColour (TextButton::buttonColourId, xazaui::background);
        b->setColour (TextButton::textColourOffId, xazaui::dim);
        panel.addAndMakeVisible (*b);
    }
    closeBand.onClick = [this] { selectBand (-1); };
    deleteBand.onClick = [this]
    {
        const int b = selected;
        selectBand (-1);
        for (auto* prm : proc.getParameters())
            if (auto* rp = dynamic_cast<RangedAudioParameter*> (prm); rp != nullptr && rp->getParameterID().startsWith (PrecisionEqProcessor::pid (b, "")))
            { rp->beginChangeGesture(); rp->setValueNotifyingHost (rp->getDefaultValue()); rp->endChangeGesture(); }
    };
    setupKnob (freq, "FREQ", panel);
    setupKnob (harm, "HARMONIC", panel);
    setupKnob (gain, "GAIN", panel);
    setupKnob (q, "Q", panel);
    setupKnob (thresh, "THRESHOLD", panel);
    setupKnob (sens, "SENSITIVITY", panel);
    setupKnob (width, "WIDTH", panel);
    setupKnob (ratio, "RATIO", panel);
    setupKnob (attack, "ATTACK", panel);
    setupKnob (release, "RELEASE", panel);
    setupKnob (range, "RANGE", panel);

    modeStatic.setTooltip ("Fixed EQ band");
    modeDyn.setTooltip ("The gain moves with the level of the band's own signal");
    modeReso.setTooltip ("Spectral: pulls down resonant peaks in the band's region (adds ~21 ms latency). Drag the node down for more depth.");
    bandOn.setTooltip ("Switch the band on or off");
    bandTrack.setTooltip ("The band follows the detected pitch x HARMONIC");
    harm.slider.setTooltip ("Multiple of the detected pitch the band sits on (1 = fundamental)");
    sens.slider.setTooltip ("How far a peak must stand out before it is reduced (lower = more action)");
    width.slider.setTooltip ("Width of the reference spectrum around each peak");
    range.slider.setTooltip ("Maximum gain change (negative cuts, positive boosts; resonance: depth)");
    closeBand.setTooltip ("Close (Esc)");
    deleteBand.setTooltip ("Remove this band (Delete)");

    // ---- header and global bar
    for (auto* t : { &autoGain, &analyser, &delta }) content.addAndMakeVisible (*t);
    content.addAndMakeVisible (presets);
    smooth.setColour (TextButton::buttonColourId, xazaui::greenDim);
    smooth.setColour (TextButton::textColourOffId, xazaui::text);
    smooth.setTooltip ("Add a resonance band over the whole spectrum (then shape it like any band)");
    smooth.onClick = [this] { addSmoothBand(); };
    content.addAndMakeVisible (smooth);
    setupKnob (rDepth, "DEPTH", content);
    setupKnob (rSharp, "SHARPNESS", content);
    setupKnob (rSelect, "SELECTIVITY", content);
    setupKnob (rSpeed, "SPEED", content);
    setupKnob (mix, "MIX", content);
    setupKnob (output, "OUTPUT", content);
    rDepth.slider.setTooltip ("Scales the depth of every resonance band");
    rSharp.slider.setTooltip ("Higher = only sharper, more prominent peaks are reduced");
    rSelect.slider.setTooltip ("Scales the reference width: higher also catches broader peaks");
    rSpeed.slider.setTooltip ("Scales attack and release of every resonance band (higher = slower)");
    mix.slider.setTooltip ("Blend of processed and dry signal (latency aligned)");
    delta.setTooltip ("Listen only to what the EQ changes");
    autoGain.setTooltip ("Keeps the loudness the same while you EQ");
    const std::pair<Knob*, const char*> globals[] = { { &rDepth, "r_depth" }, { &rSharp, "r_sharp" }, { &rSelect, "r_select" },
                                                      { &rSpeed, "r_speed" }, { &mix, "mix" }, { &output, "output" } };
    for (const auto& [k, id] : globals)
        globalAtts.push_back (std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.state, id, k->slider));
    autoAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.state, "autogain", autoGain);
    deltaAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.state, "delta", delta);
    analyser.setToggleState (true, dontSendNotification);
    analyser.onClick = [this] { graph.showAnalyser = analyser.getToggleState(); };

    int id = 1;
    for (const auto& fp : PrecisionEqProcessor::factoryPresets()) presets.addItem (fp.name, id++);
    presets.setTextWhenNothingSelected ("Factory presets");
    presets.onChange = [this] { selectBand (-1); proc.applyFactoryPreset (presets.getSelectedId() - 1); };

    window.resize ((size_t) fftSize);
    for (int i = 0; i < fftSize; ++i) window[(size_t) i] = 0.5f - 0.5f * std::cos (MathConstants<float>::twoPi * (float) i / (float) fftSize);
    selectBand (-1);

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

void PrecisionEqEditor::setupKnob (Knob& k, const char* name, Component& parent, int textW)
{
    if (&parent == &panel) textW = 56;
    k.slider.setTextBoxStyle (Slider::TextBoxBelow, false, textW, 16);
    k.label.setText (name, dontSendNotification);
    k.label.setJustificationType (Justification::centred);
    k.label.setFont (FontOptions (10.5f, Font::bold));
    parent.addAndMakeVisible (k.slider);
    parent.addAndMakeVisible (k.label);
}

void PrecisionEqEditor::selectBand (int b)
{
    selected = b >= 0 && b < numBands ? b : -1;
    onAtt.reset(); trackAtt.reset(); typeAtt.reset(); slopeAtt.reset(); routeAtt.reset();
    for (auto* k : { &freq, &gain, &q, &thresh, &ratio, &attack, &release, &range, &sens, &width, &harm }) k->attachment.reset();
    graph.setSelected (selected);
    shownMode = -1;
    if (selected < 0) { panel.setVisible (false); return; }

    auto& s = proc.state;
    auto attach = [&] (Knob& k, const char* field)
    { k.attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (s, PrecisionEqProcessor::pid (selected, field), k.slider); };
    attach (freq, "freq"); attach (gain, "gain"); attach (q, "q");
    attach (thresh, "thresh"); attach (ratio, "ratio"); attach (attack, "attack"); attach (release, "release"); attach (range, "range");
    attach (sens, "sens"); attach (width, "width"); attach (harm, "harm");
    trackAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (s, PrecisionEqProcessor::pid (selected, "track"), bandTrack);
    onAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (s, PrecisionEqProcessor::pid (selected, "on"), bandOn);
    typeAtt = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (s, PrecisionEqProcessor::pid (selected, "type"), type);
    slopeAtt = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (s, PrecisionEqProcessor::pid (selected, "slope"), slope);
    routeAtt = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (s, PrecisionEqProcessor::pid (selected, "route"), route);
    panel.band = selected;
    panel.title = "BAND " + String (selected + 1);
    layoutPanel();
    panel.setVisible (true);
    panel.toFront (false);
}

bool PrecisionEqEditor::keyPressed (const KeyPress& k)
{
    if (k == KeyPress::escapeKey) { selectBand (-1); return true; }
    if ((k == KeyPress::deleteKey || k == KeyPress::backspaceKey) && selected >= 0) { deleteBand.triggerClick(); return true; }
    return false;
}

void PrecisionEqEditor::addSmoothBand()
{
    const auto p = proc.readParams();
    int b = -1;
    for (int i = 0; i < numBands && b < 0; ++i) if (! p.bands[(size_t) i].on) b = i;
    if (b < 0) return;
    auto set = [&] (const char* field, float v)
    {
        if (auto* prm = proc.state.getParameter (PrecisionEqProcessor::pid (b, field)))
        { prm->beginChangeGesture(); prm->setValueNotifyingHost (prm->convertTo0to1 (v)); prm->endChangeGesture(); }
    };
    set ("type", (float) (int) BandType::Tilt);   // Tilt = whole-spectrum region in resonance mode
    set ("freq", 1000.0f); set ("gain", 0.0f); set ("route", 0.0f); set ("dyn", 0.0f);
    set ("reso", 1.0f); set ("sens", 6.0f); set ("width", 1.0f); set ("ratio", 4.0f);
    set ("attack", 5.0f); set ("release", 80.0f); set ("range", -6.0f);
    set ("on", 1.0f);
    selectBand (b);
}

void PrecisionEqEditor::layoutPanel (bool followNode)
{
    if (selected < 0) return;
    const auto p = proc.readParams().bands[(size_t) selected];
    const int mode = p.resonance ? 2 : (p.dynamic && usesGain (p.type) ? 1 : 0);
    const int kw = 62, kh = 76;
    std::vector<Knob*> knobs { p.track ? &harm : &freq };
    if (! p.resonance) knobs.push_back (&gain);   // resonance bands do not use gain
    knobs.push_back (&q);
    if (mode == 1) for (auto* k : { &thresh, &ratio, &attack, &release, &range }) knobs.push_back (k);
    if (mode == 2) for (auto* k : { &sens, &width, &ratio, &attack, &release, &range }) knobs.push_back (k);
    const int w = jmax (470, (int) knobs.size() * kw + 20), h = 8 + 26 + 4 + 24 + 6 + kh + 8;

    // place next to the node, inside the graph
    const auto ga = graph.getBounds();
    const auto live = proc.meters().bandFreqHz[(size_t) selected].load();
    const double f = p.track && live > 0.0f ? (double) live : p.freq;
    const float nx = (float) ga.getX() + (float) (std::log (jlimit (EqGraph::fLo, EqGraph::fHi, f) / EqGraph::fLo) / std::log (EqGraph::fHi / EqGraph::fLo)) * (float) ga.getWidth();
    double db = 0.0;
    if (p.resonance) db = -std::abs (p.rangeDb);
    else if (usesGain (p.type)) db = p.type == BandType::Tilt ? 0.5 * p.gainDb : p.gainDb;
    const float ny = (float) ga.getY() + (float) ((0.5 - jlimit (-EqGraph::dbRange, EqGraph::dbRange, db) / (2.0 * EqGraph::dbRange)) * ga.getHeight());
    int x = (int) nx - w / 2;
    int y = ny < ga.getCentreY() ? (int) ny + 22 : (int) ny - h - 22;
    if (! followNode && panel.isVisible()) { x = panel.getX(); y = panel.getY(); }   // the panel stays put while it is being used
    x = jlimit (ga.getX() + 6, ga.getRight() - w - 6, x);
    y = jlimit (ga.getY() + 6, ga.getBottom() - h - 6, y);
    panel.setBounds (x, y, w, h);

    // contents
    auto r = panel.getLocalBounds().reduced (8);
    auto row1 = r.removeFromTop (26);
    row1.removeFromLeft (66);   // title is painted here
    closeBand.setBounds (row1.removeFromRight (26).reduced (1));
    row1.removeFromRight (4);
    deleteBand.setBounds (row1.removeFromRight (62).reduced (1));
    row1.removeFromRight (6);
    bandOn.setBounds (row1.removeFromLeft (52));
    type.setBounds (row1.removeFromLeft (104).reduced (1));
    const bool cut = p.type == BandType::LowCut || p.type == BandType::HighCut;
    slope.setVisible (cut);
    if (cut) slope.setBounds (row1.removeFromLeft (94).reduced (1));
    route.setBounds (row1.removeFromLeft (82).reduced (1));
    r.removeFromTop (4);
    auto row2 = r.removeFromTop (24);
    modeStatic.setBounds (row2.removeFromLeft (64));
    modeDyn.setBounds (row2.removeFromLeft (76).withTrimmedLeft (2));
    modeReso.setBounds (row2.removeFromLeft (100).withTrimmedLeft (2));
    row2.removeFromLeft (10);
    bandTrack.setBounds (row2.removeFromLeft (120));
    r.removeFromTop (6);
    for (auto* k : { &freq, &harm, &gain, &q, &thresh, &sens, &width, &ratio, &attack, &release, &range })
    { k->slider.setVisible (false); k->label.setVisible (false); }
    for (auto* k : knobs)
    {
        auto c = r.removeFromLeft (kw);
        k->label.setBounds (c.removeFromTop (14));
        k->slider.setBounds (c);
        k->slider.setVisible (true); k->label.setVisible (true);
    }
    range.label.setText (p.resonance ? "DEPTH" : "RANGE", dontSendNotification);
    modeStatic.setToggleState (mode == 0, dontSendNotification);
    modeDyn.setToggleState (mode == 1, dontSendNotification);
    modeReso.setToggleState (mode == 2, dontSendNotification);
    modeDyn.setEnabled (usesGain (p.type));
    gain.slider.setEnabled (usesGain (p.type) && ! p.resonance);
    q.slider.setEnabled (usesQ (p.type, p.slope) || p.resonance);
    panel.repaint();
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
    barArea = body.removeFromBottom (92);
    body.removeFromBottom (10);
    meterArea = body.removeFromRight (44);
    body.removeFromRight (10);
    graphArea = body;
    graph.setBounds (graphArea);

    auto bar = barArea.reduced (10, 6);
    smooth.setBounds (bar.removeFromLeft (110).withSizeKeepingCentre (110, 34));
    bar.removeFromLeft (14);
    resoArea = bar.removeFromLeft (4 * 82 + 16);
    auto ra = resoArea.reduced (8, 0).withTrimmedTop (2).withTrimmedBottom (12);
    auto place = [] (Knob& k, Rectangle<int> c) { k.label.setBounds (c.removeFromTop (14)); k.slider.setBounds (c); };
    for (auto* k : { &rDepth, &rSharp, &rSelect, &rSpeed }) place (*k, ra.removeFromLeft (82));
    output.slider.setTextBoxStyle (Slider::TextBoxBelow, false, 70, 16);
    place (output, bar.removeFromRight (84));
    bar.removeFromRight (10);
    place (mix, bar.removeFromRight (84));
    bar.removeFromRight (6);
    delta.setBounds (bar.removeFromRight (90).withSizeKeepingCentre (90, 26));
    layoutPanel();
}

void BandPanel::paint (Graphics& g)
{
    using namespace xazaui;
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (panel.withAlpha (0.97f)); g.fillRoundedRectangle (r, 6.0f);
    g.setColour (bandColour (band)); g.drawRoundedRectangle (r, 6.0f, 1.5f);
    g.fillEllipse (10.0f, 14.0f, 10.0f, 10.0f);
    g.setColour (text); g.setFont (FontOptions (12.0f, Font::bold));
    g.drawText (title, 24, 8, 60, 26, Justification::centredLeft);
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
    if (proc.getLatencySamples() != shownLatency) { shownLatency = proc.getLatencySamples(); repaint (0, 0, getWidth(), getHeight() / 10); }
    if (selected >= 0)
    {
        const auto p = proc.readParams().bands[(size_t) selected];
        if (! p.on && ! panel.isMouseOverOrDragging (true)) { selectBand (-1); return; }
        // The panel follows the node only while the node itself is dragged on the graph, or a pitch-tracked
        // band moves while the panel is not in use. Editing from the panel's own knobs never moves it.
        layoutPanel (graph.isDraggingNode() || (p.track && ! panel.isMouseOverOrDragging (true)));
    }
    bool anyReso = false;
    for (const auto& b : proc.readParams().bands) anyReso = anyReso || (b.on && b.resonance);
    for (auto* k : { &rDepth, &rSharp, &rSelect, &rSpeed }) k->slider.setEnabled (anyReso);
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
    const int lat = proc.getLatencySamples();
    g.drawText (lat == 0 ? String ("MINIMUM PHASE  |  ZERO LATENCY  |  ANALOG-MATCHED")
                         : "MINIMUM PHASE  |  RESONANCE MODE: " + String (1000.0 * lat / jmax (1.0, proc.getSampleRate()), 1) + " ms LATENCY",
                320, 18, 420, 20, Justification::centredLeft);
    g.setColour (panelEdge); g.drawHorizontalLine (56, 0.0f, (float) designW);

    auto ba = barArea.toFloat();
    g.setColour (xazaui::panel); g.fillRoundedRectangle (ba, 4.0f);
    g.setColour (panelEdge); g.drawRoundedRectangle (ba, 4.0f, 1.0f);
    g.drawRoundedRectangle (resoArea.toFloat(), 4.0f, 1.0f);
    g.setColour (dim); g.setFont (FontOptions (9.5f, Font::bold));
    g.drawText ("GLOBAL  -  APPLIES TO EVERY RESONANCE BAND", resoArea.withTrimmedTop (resoArea.getHeight() - 13), Justification::centred);

    // peak meters (in / out)
    auto ma = meterArea.toFloat();
    g.setColour (xazaui::panel); g.fillRoundedRectangle (ma, 4.0f);
    g.setColour (panelEdge); g.drawRoundedRectangle (ma, 4.0f, 1.0f);
    auto meterBar = [&] (Rectangle<float> r, float db)
    {
        g.setColour (background); g.fillRect (r);
        const float n = jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f);
        g.setColour (db > -0.1f ? warn : green);
        g.fillRect (r.withTop (r.getBottom() - n * r.getHeight()));
    };
    auto inner = ma.reduced (6.0f, 22.0f);
    meterBar (inner.removeFromLeft (inner.getWidth() * 0.5f - 2.0f), inPeak);
    inner.removeFromLeft (4.0f);
    meterBar (inner, outPeak);
    g.setColour (dim); g.setFont (FontOptions (9.0f));
    g.drawText ("IN OUT", ma.withHeight (18.0f).toNearestInt(), Justification::centred);
    g.drawText (outPeak <= -119.0f ? String ("-inf") : String (outPeak, 1), ma.withTop (ma.getBottom() - 18.0f).toNearestInt(), Justification::centred);
    if (proc.readParams().autoGain)
    {
        g.setColour (dim); g.setFont (FontOptions (10.0f));
        g.drawText ("auto gain " + String (proc.meters().autoGainDb.load(), 2) + " dB", 640, 38, 200, 14, Justification::centredLeft);
    }
}

void PrecisionEqEditor::setMode (int m)
{
    if (selected < 0) return;
    auto set = [&] (const char* field, float v)
    {
        if (auto* prm = proc.state.getParameter (PrecisionEqProcessor::pid (selected, field)))
        { prm->beginChangeGesture(); prm->setValueNotifyingHost (prm->convertTo0to1 (v)); prm->endChangeGesture(); }
    };
    set ("dyn", m == 1 ? 1.0f : 0.0f);
    set ("reso", m == 2 ? 1.0f : 0.0f);
    set ("on", 1.0f);
    layoutPanel (false);
}
