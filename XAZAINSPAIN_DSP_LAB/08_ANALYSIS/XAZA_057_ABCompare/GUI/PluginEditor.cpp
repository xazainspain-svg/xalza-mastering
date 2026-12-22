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
constexpr double fMin = 20.0, fMax = 20000.0, slopeDb = 4.5, rangeDb = 84.0, diffRange = 12.0;
String lufs (float v) { return v <= -199.0f ? String ("--") : String (v, 1); }
} // namespace

float CompareDisplay::xOf (double f) const noexcept { return plot.getX() + plot.getWidth() * (float) (std::log (f / fMin) / std::log (fMax / fMin)); }

void CompareDisplay::update()
{
    const double rate = proc.engine.sampleRate();
    if (! xaza::dsp::exactlyEqual (rate, fs))
    {
        fs = rate;
        for (auto* a : { &anA, &anB }) { a->prepare (fs, 8192); a->setChannel (xaza::spec::Channel::Mid); a->setAverageMs (600.0); }
    }
    proc.engine.captureA.read ([this] (const float* l, const float* r, int n) { anA.push (l, r, n); });
    proc.engine.captureB.read ([this] (const float* l, const float* r, int n) { anB.push (l, r, n); });
    repaint();
}

void CompareDisplay::paint (Graphics& g)
{
    using namespace xazaui;
    auto r = getLocalBounds().toFloat();
    g.setColour (background); g.fillRect (r);
    auto area = r.withTrimmedLeft (40).withTrimmedRight (6).withTrimmedBottom (18).withTrimmedTop (4);
    diff = area.removeFromBottom (area.getHeight() * 0.28f);
    area.removeFromBottom (8);
    plot = area;
    g.setFont (FontOptions (10.0f));
    for (double f : { 20.0, 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0, 20000.0 })
    {
        const float x = xOf (f);
        g.setColour (panelEdge); g.drawVerticalLine ((int) x, plot.getY(), plot.getBottom()); g.drawVerticalLine ((int) x, diff.getY(), diff.getBottom());
        g.setColour (dim); g.drawText (f >= 1000.0 ? String (roundToInt (f / 1000.0)) + "k" : String (roundToInt (f)), (int) jmin (x - 20.0f, diff.getRight() - 40.0f), (int) diff.getBottom() + 3, 40, 12, f > 15000.0 ? Justification::centredRight : Justification::centred);
    }
    auto yOf = [this] (double db) { return plot.getY() + plot.getHeight() * (float) jlimit (0.0, 1.0, -db / rangeDb); };
    auto yDiff = [this] (double db) { return diff.getCentreY() - diff.getHeight() * 0.5f * (float) jlimit (-1.0, 1.0, db / diffRange); };
    for (double d = 0.0; d > -rangeDb + 1.0; d -= 12.0)
    {
        g.setColour (panelEdge.withAlpha (0.6f)); g.drawHorizontalLine ((int) yOf (d), plot.getX(), plot.getRight());
        g.setColour (dim); g.drawText (String ((int) d), 0, (int) yOf (d) - 6, 34, 12, Justification::centredRight);
    }
    for (double d : { -12.0, -6.0, 0.0, 6.0, 12.0 })
    {
        g.setColour (panelEdge.withAlpha (std::abs (d) < 0.5 ? 1.0f : 0.5f)); g.drawHorizontalLine ((int) yDiff (d), diff.getX(), diff.getRight());
        g.setColour (dim); g.drawText ((d > 0 ? "+" : "") + String ((int) d), 0, (int) yDiff (d) - 6, 34, 12, Justification::centredRight);
    }
    if (fs <= 0.0) return;
    using C = xaza::spec::Analyzer::Curve;
    const int pts = jmax (64, (int) plot.getWidth() / 2);
    Path pa, pb, pd;
    for (int i = 0; i <= pts; ++i)
    {
        const double t = (double) i / pts, f = fMin * std::pow (fMax / fMin, t);
        const double a = anA.level (C::Average, f, 6.0, slopeDb), b = anB.level (C::Average, f, 6.0, slopeDb);
        const float x = plot.getX() + plot.getWidth() * (float) t;
        if (i == 0) { pa.startNewSubPath (x, yOf (a)); pb.startNewSubPath (x, yOf (b)); pd.startNewSubPath (x, yDiff (a - b)); }
        else { pa.lineTo (x, yOf (a)); pb.lineTo (x, yOf (b)); pd.lineTo (x, yDiff (a - b)); }
    }
    g.saveState(); g.reduceClipRegion (plot.toNearestInt());
    Path fill (pa); fill.lineTo (plot.getRight(), plot.getBottom()); fill.lineTo (plot.getX(), plot.getBottom()); fill.closeSubPath();
    g.setColour (green.withAlpha (0.12f)); g.fillPath (fill);
    g.setColour (warn.withAlpha (0.95f)); g.strokePath (pb, PathStrokeType (1.6f));
    g.setColour (green); g.strokePath (pa, PathStrokeType (1.8f));
    g.restoreState();
    g.saveState(); g.reduceClipRegion (diff.toNearestInt());
    g.setColour (text.withAlpha (0.85f)); g.strokePath (pd, PathStrokeType (1.4f));
    g.restoreState();
    g.setFont (FontOptions (11.0f, Font::bold));
    g.setColour (green); g.drawText ("A  mix", (int) plot.getX() + 8, (int) plot.getY() + 4, 80, 14, Justification::centredLeft);
    g.setColour (warn); g.drawText ("B  reference (matched)", (int) plot.getX() + 80, (int) plot.getY() + 4, 200, 14, Justification::centredLeft);
    g.setColour (dim); g.setFont (FontOptions (10.0f));
    g.drawText ("1/6 oct, 600 ms, slope 4.5 dB/oct", plot.reduced (8, 4).toNearestInt(), Justification::topRight);
    g.drawText ("A - B (dB): above 0 = the mix has more", diff.reduced (8, 2).toNearestInt(), Justification::topLeft);
    if (cursorX >= plot.getX() && cursorX <= plot.getRight())
    {
        const double f = fMin * std::pow (fMax / fMin, (double) ((cursorX - plot.getX()) / plot.getWidth()));
        const double a = anA.level (C::Average, f, 6.0, 0.0), b = anB.level (C::Average, f, 6.0, 0.0);
        g.setColour (text.withAlpha (0.5f)); g.drawVerticalLine ((int) cursorX, plot.getY(), diff.getBottom());
        auto box = Rectangle<float> (cursorX + 10, plot.getY() + 24, 170, 58);
        if (box.getRight() > plot.getRight()) box.setX (cursorX - 180);
        g.setColour (panel.withAlpha (0.92f)); g.fillRoundedRectangle (box, 3); g.setColour (panelEdge); g.drawRoundedRectangle (box, 3, 1);
        auto t = box.reduced (8, 4);
        g.setColour (text); g.setFont (FontOptions (12.0f, Font::bold)); g.drawText (String (f, f < 100 ? 1 : 0) + " Hz (1/6 oct)", t.removeFromTop (16).toNearestInt(), Justification::centredLeft);
        g.setFont (FontOptions (11.0f));
        g.setColour (green); g.drawText ("A " + String (a, 1) + " dB", t.removeFromTop (15).toNearestInt(), Justification::centredLeft);
        g.setColour (warn); g.drawText ("B " + String (b, 1) + " dB   A-B " + String (a - b, 1), t.removeFromTop (15).toNearestInt(), Justification::centredLeft);
    }
}

ABCompareEditor::ABCompareEditor (ABCompareProcessor& p) : AudioProcessorEditor (p), proc (p), display (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);
    content.addAndMakeVisible (display);
    display.setTooltip ("Spectrum of the mix (A, green) and of the reference after the level match (B, amber); below, their difference.");

    preset.setTextWhenNothingSelected ("Presets");
    int id = 1; for (const auto& f : ABCompareProcessor::factoryPresets()) preset.addItem (f.name, id++);
    preset.onChange = [this] { proc.applyFactoryPreset (preset.getSelectedId() - 1); };
    content.addAndMakeVisible (preset);

    for (auto* b : { &aButton, &bButton })
    {
        b->setClickingTogglesState (false);
        b->setColour (TextButton::buttonColourId, xazaui::panel);
        b->setColour (TextButton::buttonOnColourId, xazaui::greenDim);
        b->setColour (TextButton::textColourOffId, xazaui::dim);
        b->setColour (TextButton::textColourOnId, xazaui::text);
        content.addAndMakeVisible (*b);
    }
    aButton.onClick = [this] { setListen (0); };
    bButton.onClick = [this] { setListen (1); };
    aButton.setTooltip ("Listen to your mix (main input)."); bButton.setTooltip ("Listen to the reference (sidechain input), level-matched.");
    resetButton.onClick = [this] { proc.engine.requestReset(); };
    resetButton.setTooltip ("Clear both meters and the held match value.");
    content.addAndMakeVisible (resetButton);
    match.addItemList ({ "Off", "Short-Term", "Integrated" }, 1);
    matchAtt = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (proc.state, "match", match);
    match.setTooltip ("Gain on B so it plays at the loudness of A: Short-Term follows the last 3 s (held in pauses), Integrated uses everything since the reset.");
    content.addAndMakeVisible (match);
    monoAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.state, "mono", mono);
    mono.setTooltip ("Sum the output to mono (check either side's mono compatibility).");
    content.addAndMakeVisible (mono);

    const char* ids[] = { "trim", "fade" };
    const char* names[] = { "REFERENCE TRIM", "SWITCH FADE" };
    const char* tips[] = { "Extra gain on B, added to the match (e.g. -1 dB to hear the reference slightly under the mix).", "Crossfade time of the A/B switch." };
    for (size_t k = 0; k < knobs.size(); ++k)
    {
        auto& kn = knobs[k];
        kn.name = names[k];
        kn.s.setTextBoxStyle (Slider::TextBoxBelow, false, 74, 18);
        kn.s.setTooltip (tips[k]);
        kn.att = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.state, ids[k], kn.s);
        content.addAndMakeVisible (kn.s);
    }

    setResizable (true, true);
    setResizeLimits (designW * 6 / 10, designH * 6 / 10, designW * 2, designH * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) designW / designH);
    setSize (designW, designH);
    display.update();
    startTimerHz (30);
}

ABCompareEditor::~ABCompareEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void ABCompareEditor::setListen (int side)
{
    if (auto* prm = proc.state.getParameter ("listen"))
    {
        prm->beginChangeGesture(); prm->setValueNotifyingHost (prm->convertTo0to1 ((float) side)); prm->endChangeGesture();
    }
}

void ABCompareEditor::resized()
{
    content.setBounds (0, 0, designW, designH);
    content.setTransform (AffineTransform::scale ((float) getWidth() / designW, (float) getHeight() / designH));
    auto header = Rectangle<int> (0, 0, designW, 56).reduced (16, 14);
    preset.setBounds (header.removeFromRight (220));

    auto body = Rectangle<int> (0, 56, designW, designH - 56).reduced (16, 12);
    ctlBox = body.removeFromBottom (130);
    body.removeFromBottom (12);
    meterBox = body.removeFromRight (300);
    body.removeFromRight (12);
    dispBox = body;
    display.setBounds (dispBox.reduced (10).withTrimmedTop (18));

    auto c = ctlBox.reduced (12, 10).withTrimmedTop (18);
    auto ab = c.removeFromLeft (380);
    aButton.setBounds (ab.removeFromLeft (185).reduced (2, 6)); ab.removeFromLeft (10); bButton.setBounds (ab.reduced (2, 6));
    c.removeFromLeft (20);
    auto mcol = c.removeFromLeft (170); mcol.removeFromTop (18);
    match.setBounds (mcol.removeFromTop (26).reduced (4, 0)); mcol.removeFromTop (10); mono.setBounds (mcol.removeFromTop (28).reduced (4, 0));
    c.removeFromLeft (10);
    for (auto& kn : knobs) { auto col = c.removeFromLeft (120); col.removeFromTop (16); kn.s.setBounds (col); }
    resetButton.setBounds (meterBox.getX() + 14, meterBox.getBottom() - 40, meterBox.getWidth() - 28, 28);
}

void ABCompareEditor::timerCallback()
{
    const bool b = proc.state.getRawParameterValue ("listen")->load() > 0.5f;
    aButton.setToggleState (! b, dontSendNotification); bButton.setToggleState (b, dontSendNotification);
    display.update();
    repaint (meterBox); repaint (0, 0, designW, 56);
}

void ABCompareEditor::paint (Graphics& g)
{
    using namespace xazaui;
    g.fillAll (background);
    g.addTransform (content.getTransform());
    g.setColour (text); g.setFont (FontOptions (19.0f, Font::bold));
    g.drawText ("XAZA AB COMPARE", 16, 8, 320, 24, Justification::centredLeft);
    g.setColour (green); g.setFont (FontOptions (10.0f));
    g.drawText ("XAZAINSPAIN AUDIO TECHNOLOGIES", 16, 30, 300, 14, Justification::centredLeft);
    g.setColour (dim); g.setFont (FontOptions (11.0f));
    g.drawText ("A = main input (mix)  |  B = sidechain (reference)  |  latency 0", 260, 12, 420, 14, Justification::centredLeft);
    const bool ref = proc.engine.referencePresent.load();
    g.setColour (ref ? dim : warn);
    g.drawText (ref ? "reference connected" : "no reference: route the reference track to the sidechain input", 260, 28, 460, 14, Justification::centredLeft);
    g.setColour (panelEdge); g.drawHorizontalLine (56, 0.0f, (float) designW);

    auto box = [&] (Rectangle<int> a, const char* title)
    {
        g.setColour (panel); g.fillRoundedRectangle (a.toFloat(), 4.0f);
        g.setColour (panelEdge); g.drawRoundedRectangle (a.toFloat(), 4.0f, 1.0f);
        g.setColour (dim); g.setFont (FontOptions (12.0f, Font::bold));
        g.drawText (title, a.reduced (12, 6).removeFromTop (16), Justification::centredLeft);
    };
    box (dispBox, "SPECTRUM");
    box (meterBox, "LOUDNESS (UNMATCHED INPUTS)");
    box (ctlBox, "COMPARE");

    // meter table
    auto m = meterBox.reduced (14, 8).withTrimmedTop (24);
    auto& A = proc.engine.readA; auto& B = proc.engine.readB;
    auto row = [&] (const char* label, String a, String b, bool big)
    {
        auto r = m.removeFromTop (big ? 34 : 26);
        g.setColour (dim); g.setFont (FontOptions (11.0f, Font::bold)); g.drawText (label, r.removeFromLeft (100), Justification::centredLeft);
        g.setFont (FontOptions (big ? 20.0f : 15.0f, Font::bold));
        g.setColour (green); g.drawText (a, r.removeFromLeft (r.getWidth() / 2), Justification::centredRight);
        g.setColour (warn); g.drawText (b, r, Justification::centredRight);
    };
    { auto r = m.removeFromTop (18); r.removeFromLeft (100); g.setFont (FontOptions (11.0f, Font::bold)); g.setColour (green); g.drawText ("A", r.removeFromLeft (r.getWidth() / 2), Justification::centredRight); g.setColour (warn); g.drawText ("B", r, Justification::centredRight); }
    row ("SHORT-TERM", lufs (A.shortTerm.load()), lufs (B.shortTerm.load()), true);
    row ("INTEGRATED", lufs (A.integrated.load()), lufs (B.integrated.load()), true);
    row ("MOMENTARY", lufs (A.momentary.load()), lufs (B.momentary.load()), false);
    row ("TRUE PEAK", lufs (A.truePeak.load()), lufs (B.truePeak.load()), false);
    row ("PLR", String (A.plr.load(), 1), String (B.plr.load(), 1), false);
    m.removeFromTop (12);
    g.setColour (panelEdge); g.drawHorizontalLine (m.getY(), (float) m.getX(), (float) m.getRight());
    m.removeFromTop (8);
    g.setColour (dim); g.setFont (FontOptions (11.0f, Font::bold)); g.drawText ("GAIN ON B", m.removeFromTop (16), Justification::centredLeft);
    const float gb = proc.engine.gainB.load();
    g.setColour (text); g.setFont (FontOptions (26.0f, Font::bold));
    g.drawText ((gb >= 0 ? "+" : "") + String (gb, 2) + " dB", m.removeFromTop (34), Justification::centredLeft);
    g.setColour (dim); g.setFont (FontOptions (10.0f));
    g.drawText ("LUFS (BS.1770-4); true peak in dBTP (max since reset)", m.removeFromTop (14), Justification::centredLeft);

    g.setFont (FontOptions (11.0f, Font::bold)); g.setColour (dim.brighter (0.4f));
    g.drawText ("LEVEL MATCH", match.getBounds().withHeight (16).translated (0, -18), Justification::centredLeft);
    for (auto& kn : knobs) g.drawText (kn.name, kn.s.getBounds().withHeight (16).translated (0, -16).expanded (10, 0), Justification::centred);
}
