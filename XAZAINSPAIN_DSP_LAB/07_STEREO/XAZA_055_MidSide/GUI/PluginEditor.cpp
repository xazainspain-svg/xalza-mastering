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
String fmtDb (float v, int d = 1) { return v <= -119.0f ? String ("--") : String (v, d) + " dB"; }
}

void Goniometer::refresh()
{
    auto& sc = engine.scope();
    const int w = sc.write.load (std::memory_order_acquire);
    constexpr int count = 1024;
    pts.resize (count);
    float peak = 1.0e-6f;
    for (int i = 0; i < count; ++i)
    {
        const int idx = (w - count + i + xaza::ms::Scope::size) & (xaza::ms::Scope::size - 1);
        const float l = sc.l[(size_t) idx].load (std::memory_order_relaxed), r = sc.r[(size_t) idx].load (std::memory_order_relaxed);
        pts[(size_t) i] = { (l - r) * 0.7071f, (l + r) * 0.7071f };   // x = side, y = mid (rotated 45 degrees)
        peak = std::max (peak, std::max (std::abs (pts[(size_t) i].x), std::abs (pts[(size_t) i].y)));
    }
    const float g = 1.0f / std::max (peak, 0.25f);   // auto-scale down to -12 dBFS, then fixed
    for (auto& p : pts) p *= g;
    repaint();
}

void Goniometer::paint (Graphics& g)
{
    using namespace xazaui;
    auto r = getLocalBounds().toFloat();
    const auto c = r.getCentre();
    const float rad = std::min (r.getWidth(), r.getHeight()) * 0.5f - 14.0f;
    g.setColour (background); g.fillEllipse (Rectangle<float> (rad * 2, rad * 2).withCentre (c));
    g.setColour (panelEdge);
    g.drawEllipse (Rectangle<float> (rad * 2, rad * 2).withCentre (c), 1.0f);
    g.drawLine (c.x, c.y - rad, c.x, c.y + rad, 1.0f);
    g.drawLine (c.x - rad, c.y, c.x + rad, c.y, 1.0f);
    const float d = rad * 0.7071f;
    g.drawLine (c.x - d, c.y - d, c.x + d, c.y + d, 0.6f);
    g.drawLine (c.x - d, c.y + d, c.x + d, c.y - d, 0.6f);
    g.setColour (dim); g.setFont (FontOptions (10.0f, Font::bold));
    g.drawText ("M", Rectangle<float> (20, 12).withCentre ({ c.x, c.y - rad - 8 }), Justification::centred);
    g.drawText ("+S", Rectangle<float> (20, 12).withCentre ({ c.x - rad - 9, c.y }), Justification::centred);
    g.drawText ("-S", Rectangle<float> (20, 12).withCentre ({ c.x + rad + 9, c.y }), Justification::centred);
    g.drawText ("L", Rectangle<float> (20, 12).withCentre ({ c.x - d - 8, c.y - d - 8 }), Justification::centred);
    g.drawText ("R", Rectangle<float> (20, 12).withCentre ({ c.x + d + 8, c.y - d - 8 }), Justification::centred);
    g.setColour (green.withAlpha (0.55f));
    for (const auto& p : pts)
    {
        const float x = c.x - p.x * rad, y = c.y - p.y * rad;
        g.fillRect (x, y, 1.6f, 1.6f);
    }
}

MidSideEditor::MidSideEditor (MidSideProcessor& p) : AudioProcessorEditor (p), proc (p), scope (p.engine)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);
    content.addAndMakeVisible (scope);

    preset.setTextWhenNothingSelected ("Presets");
    int id = 1; for (const auto& f : MidSideProcessor::factoryPresets()) preset.addItem (f.name, id++);
    preset.onChange = [this] { proc.applyFactoryPreset (preset.getSelectedId() - 1); };
    content.addAndMakeVisible (preset);

    const char* ids[] = { "mid", "side", "width", "balance", "monohz", "output" };
    const char* names[] = { "MID", "SIDE", "WIDTH", "BALANCE", "MONO BASS FREQ", "OUTPUT" };
    const char* tips[] = { "Mid (L+R)/2 gain.", "Side (L-R)/2 gain.", "Side scaling: 0 % = mono, 100 % = unchanged, 200 % = side +6 dB.",
                           "Left/right balance. Centre = 0 dB on both sides; the opposite side is attenuated.",
                           "Below this frequency the side is removed (4th-order Linkwitz-Riley). Above it, mid and side share the same phase so the image is unchanged.",
                           "Output gain." };
    for (size_t k = 0; k < knobs.size(); ++k)
    {
        auto& kn = knobs[k];
        kn.name = names[k];
        kn.s.setTextBoxStyle (Slider::TextBoxBelow, false, 80, 18);
        kn.s.setTooltip (tips[k]);
        kn.att = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.state, ids[k], kn.s);
        content.addAndMakeVisible (kn.s);
    }
    knobs[0].s.setDoubleClickReturnValue (true, 0.0); knobs[1].s.setDoubleClickReturnValue (true, 0.0);
    knobs[2].s.setDoubleClickReturnValue (true, 100.0); knobs[3].s.setDoubleClickReturnValue (true, 0.0);
    knobs[4].s.setDoubleClickReturnValue (true, 120.0); knobs[5].s.setDoubleClickReturnValue (true, 0.0);

    const std::pair<ToggleButton*, const char*> toggles[] = { { &monoBass, "monobass" }, { &swap, "swap" }, { &invL, "invl" }, { &invR, "invr" }, { &inMs, "inms" }, { &outMs, "outms" } };
    for (auto [b, pid] : toggles)
    {
        buttonAtts.push_back (std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.state, pid, *b));
        content.addAndMakeVisible (*b);
    }
    monoBass.setTooltip ("Makes everything below the Mono Bass frequency mono (side removed).");
    swap.setTooltip ("Swaps left and right."); invL.setTooltip ("Inverts the polarity of the left input."); invR.setTooltip ("Inverts the polarity of the right input.");
    inMs.setTooltip ("Input is already M/S encoded (left = mid, right = side)."); outMs.setTooltip ("Writes M/S (left = mid, right = side) instead of left/right.");

    const char* ln[] = { "STEREO", "MID", "SIDE" };
    for (int k = 0; k < 3; ++k)
    {
        auto& b = listen[(size_t) k];
        b.setButtonText (ln[k]);
        b.setClickingTogglesState (false);
        b.setColour (TextButton::buttonColourId, xazaui::panel);
        b.setColour (TextButton::buttonOnColourId, xazaui::greenDim);
        b.setColour (TextButton::textColourOffId, xazaui::dim);
        b.setColour (TextButton::textColourOnId, xazaui::text);
        b.onClick = [this, k] { if (auto* prm = proc.state.getParameter ("listen")) prm->setValueNotifyingHost (prm->convertTo0to1 ((float) k)); };
        content.addAndMakeVisible (b);
    }
    listen[0].setTooltip ("Normal stereo output."); listen[1].setTooltip ("Listen to the mid only (both speakers)."); listen[2].setTooltip ("Listen to the side only (both speakers).");

    setResizable (true, true);
    setResizeLimits (designW * 6 / 10, designH * 6 / 10, designW * 2, designH * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) designW / designH);
    setSize (designW, designH);
    startTimerHz (30);
}

MidSideEditor::~MidSideEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void MidSideEditor::resized()
{
    content.setBounds (0, 0, designW, designH);
    content.setTransform (AffineTransform::scale ((float) getWidth() / designW, (float) getHeight() / designH));
    auto header = Rectangle<int> (0, 0, designW, 56).reduced (16, 14);
    preset.setBounds (header.removeFromRight (200));
    header.removeFromRight (16);
    for (int k = 2; k >= 0; --k) { listen[(size_t) k].setBounds (header.removeFromRight (70)); header.removeFromRight (4); }

    auto body = Rectangle<int> (0, 56, designW, designH - 56).reduced (16, 12);
    scopeBox = body.removeFromLeft (330);
    body.removeFromLeft (12);
    meterBox = body.removeFromRight (200);
    body.removeFromRight (12);
    routeBox = body.removeFromBottom (92);
    body.removeFromBottom (12);
    knobBox = body;
    scope.setBounds (scopeBox.reduced (8).withTrimmedTop (18).withTrimmedBottom (76));

    auto kb = knobBox.reduced (10).withTrimmedTop (18);
    const int kw = kb.getWidth() / 3, kh = kb.getHeight() / 2;
    for (int k = 0; k < 6; ++k)
    {
        auto cell = Rectangle<int> (kb.getX() + (k % 3) * kw, kb.getY() + (k / 3) * kh, kw, kh).reduced (8, 4);
        cell.removeFromTop (16);
        if (k == 4) { monoBass.setBounds (cell.removeFromBottom (26).reduced (8, 0)); cell.removeFromBottom (2); }
        knobs[(size_t) k].s.setBounds (cell);
    }
    auto rb = routeBox.reduced (10).withTrimmedTop (22);
    const int bw = rb.getWidth() / 5;
    ToggleButton* rt[] = { &swap, &invL, &invR, &inMs, &outMs };
    for (int k = 0; k < 5; ++k) rt[k]->setBounds (Rectangle<int> (rb.getX() + k * bw, rb.getY(), bw, 30).reduced (4, 0));
}

void MidSideEditor::timerCallback()
{
    const auto& m = proc.engine.meters();
    auto ease = [] (float& v, float t, float a = 0.35f) { v += a * (t - v); };
    ease (corrIn, m.correlationIn.load()); ease (corrOut, m.correlationOut.load());
    ease (midDb, m.midDb.load()); ease (sideDb, m.sideDb.load()); ease (smDb, m.sideToMidDb.load());
    ease (monoDb, m.monoSumDb.load()); ease (bal, m.balanceOut.load());
    const int l = (int) proc.state.getRawParameterValue ("listen")->load();
    for (int k = 0; k < 3; ++k) listen[(size_t) k].setToggleState (k == l, dontSendNotification);
    knobs[4].s.setEnabled (monoBass.getToggleState());
    scope.refresh();
    repaint();
}

void MidSideEditor::paint (Graphics& g)
{
    using namespace xazaui;
    g.fillAll (background);
    g.addTransform (content.getTransform());
    g.setColour (text); g.setFont (FontOptions (19.0f, Font::bold));
    g.drawText ("XAZA MID SIDE", 16, 8, 300, 24, Justification::centredLeft);
    g.setColour (green); g.setFont (FontOptions (10.0f));
    g.drawText ("XAZAINSPAIN AUDIO TECHNOLOGIES", 16, 30, 300, 14, Justification::centredLeft);
    g.setColour (dim); g.setFont (FontOptions (11.0f));
    g.drawText ("M/S matrix  |  mono bass  |  0 latency", 240, 20, 260, 16, Justification::centredLeft);
    g.drawText ("LISTEN", listen[0].getX() - 52, 20, 46, 16, Justification::centredRight);
    g.setColour (panelEdge); g.drawHorizontalLine (56, 0.0f, (float) designW);

    auto box = [&] (Rectangle<int> a, const char* title)
    {
        g.setColour (panel); g.fillRoundedRectangle (a.toFloat(), 4.0f);
        g.setColour (panelEdge); g.drawRoundedRectangle (a.toFloat(), 4.0f, 1.0f);
        g.setColour (dim); g.setFont (FontOptions (12.0f, Font::bold));
        g.drawText (title, a.reduced (12, 6).removeFromTop (16), Justification::centredLeft);
    };
    box (scopeBox, "GONIOMETER");
    box (knobBox, "MID / SIDE");
    box (routeBox, "ROUTING");
    box (meterBox, "METERS (OUTPUT)");

    // correlation bars under the scope
    auto corrBar = [&] (Rectangle<int> a, const char* label, float v)
    {
        auto head = a.removeFromTop (14);
        g.setColour (dim); g.setFont (FontOptions (10.0f, Font::bold));
        g.drawText (label, head, Justification::centredLeft);
        g.setColour (v < 0.0f ? red : text); g.setFont (FontOptions (11.0f, Font::bold));
        g.drawText ((v >= 0.0f ? "+" : "") + String (v, 2), head, Justification::centredRight);
        auto bar = a.removeFromTop (12).toFloat();
        g.setColour (background); g.fillRect (bar);
        const float cx = bar.getCentreX(), x = cx + v * bar.getWidth() * 0.5f;
        g.setColour (v < 0.0f ? red : green);
        g.fillRect (Rectangle<float> (std::min (cx, x), bar.getY(), std::abs (x - cx), bar.getHeight()));
        g.setColour (panelEdge); g.drawVerticalLine ((int) cx, bar.getY(), bar.getBottom());
        g.setColour (dim); g.setFont (FontOptions (9.0f));
        g.drawText ("-1", bar.withY (bar.getBottom()).withHeight (12), Justification::centredLeft);
        g.drawText ("+1", bar.withY (bar.getBottom()).withHeight (12), Justification::centredRight);
    };
    auto cb = scopeBox.reduced (14, 8).removeFromBottom (76);
    corrBar (cb.removeFromTop (36), "CORRELATION IN", corrIn);
    corrBar (cb, "CORRELATION OUT", corrOut);

    for (size_t k = 0; k < knobs.size(); ++k)
    {
        g.setColour (knobs[k].s.isEnabled() ? text : dim); g.setFont (FontOptions (11.0f, Font::bold));
        g.drawText (knobs[k].name, knobs[k].s.getBounds().withHeight (16).translated (0, -16), Justification::centred);
    }

    // meters
    auto mb = meterBox.reduced (12, 8).withTrimmedTop (24);
    auto level = [&] (const char* label, float db, Colour c)
    {
        auto row = mb.removeFromTop (40);
        g.setColour (dim); g.setFont (FontOptions (10.0f, Font::bold));
        g.drawText (label, row.removeFromTop (14), Justification::centredLeft);
        g.setColour (text); g.setFont (FontOptions (11.0f));
        g.drawText (fmtDb (db), row.removeFromTop (14), Justification::centredRight);
        auto bar = row.removeFromTop (8).toFloat();
        g.setColour (background); g.fillRect (bar);
        const float f = jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f);
        g.setColour (c); g.fillRect (bar.withWidth (bar.getWidth() * f));
    };
    level ("MID RMS", midDb, green);
    level ("SIDE RMS", sideDb, green.withAlpha (0.6f));
    auto readout = [&] (const char* label, const String& v, Colour c)
    {
        auto row = mb.removeFromTop (34);
        g.setColour (dim); g.setFont (FontOptions (10.0f, Font::bold));
        g.drawText (label, row.removeFromTop (14), Justification::centredLeft);
        g.setColour (c); g.setFont (FontOptions (15.0f, Font::bold));
        g.drawText (v, row, Justification::centredRight);
    };
    readout ("SIDE / MID", smDb <= -119.0f ? String ("--") : String (smDb, 1) + " dB", text);
    readout ("MONO SUM vs STEREO", String (monoDb, 1) + " dB", monoDb < -3.0f ? warn : text);
    readout ("BALANCE (R-L)", String (bal * 100.0f, 0) + " %", std::abs (bal) > 0.2f ? warn : text);
    g.setColour (dim); g.setFont (FontOptions (9.5f));
    g.drawFittedText ("Mono sum: 0 dB = identical channels, -3 dB = uncorrelated, very low = out of phase.", mb.removeFromTop (40), Justification::topLeft, 3);
}
