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
String fmt (double v, int decimals = 1, const String& unit = {})
{
    if (v <= -199.0) return "--";
    return String (v, decimals) + (unit.isEmpty() ? "" : " " + unit);
}
}

LoudnessAnalyzerEditor::LoudnessAnalyzerEditor (LoudnessAnalyzerProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);
    if (auto* c = dynamic_cast<AudioParameterChoice*> (proc.state.getParameter ("target"))) target.addItemList (c->choices, 1);
    target.setTooltip ("Delivery target. Streaming values are the platforms' published normalisation levels (they can change); EBU R128 and ATSC A/85 are broadcast standards.");
    targetAtt = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (proc.state, "target", target);
    for (auto* s : { &customLufs, &customTp })
    {
        s->setTextBoxStyle (Slider::TextBoxRight, false, 64, 20);
        s->setColour (Slider::thumbColourId, xazaui::green);
        s->setColour (Slider::trackColourId, xazaui::greenDim);
        s->setColour (Slider::backgroundColourId, xazaui::background);
        content.addAndMakeVisible (*s);
    }
    customLufs.setTooltip ("Custom target loudness (used when the target is Custom).");
    customTp.setTooltip ("Custom true-peak limit (used when the target is Custom).");
    lufsAtt = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.state, "customlufs", customLufs);
    tpAtt = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.state, "customtp", customTp);
    reset.setTooltip ("Clears integrated loudness, range, maxima and history.");
    reset.onClick = [this] { proc.engine.requestReset(); };
    reset.setColour (TextButton::buttonColourId, xazaui::panel);
    reset.setColour (TextButton::textColourOffId, xazaui::text);
    pause.setTooltip ("Freezes the measurement (audio still passes).");
    resetOnPlay.setTooltip ("Starts a new measurement each time the host transport starts playing.");
    pauseAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.state, "pause", pause);
    playAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.state, "resetonplay", resetOnPlay);
    for (auto* c : std::initializer_list<Component*> { &target, &reset, &pause, &resetOnPlay }) content.addAndMakeVisible (*c);

    setResizable (true, true);
    setResizeLimits (designW * 6 / 10, designH * 6 / 10, designW * 2, designH * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) designW / designH);
    setSize (designW, designH);
    startTimerHz (20);
}

LoudnessAnalyzerEditor::~LoudnessAnalyzerEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void LoudnessAnalyzerEditor::resized()
{
    content.setBounds (0, 0, designW, designH);
    content.setTransform (AffineTransform::scale ((float) getWidth() / designW, (float) getHeight() / designH));
    auto header = Rectangle<int> (0, 0, designW, 56).reduced (16, 14);
    resetOnPlay.setBounds (header.removeFromRight (124));
    header.removeFromRight (6);
    pause.setBounds (header.removeFromRight (70));
    header.removeFromRight (6);
    reset.setBounds (header.removeFromRight (70));
    header.removeFromRight (14);
    target.setBounds (header.removeFromRight (150));

    auto body = Rectangle<int> (0, 56, designW, designH - 56).reduced (16, 10);
    historyArea = body.removeFromBottom (170);
    body.removeFromBottom (10);
    meterArea = body.removeFromRight (190);
    body.removeFromRight (10);
    targetArea = body.removeFromRight (250);
    body.removeFromRight (10);
    mainArea = body;
    auto custom = targetArea.reduced (10).removeFromBottom (56);
    customLufs.setBounds (custom.removeFromTop (26).withTrimmedLeft (54));
    custom.removeFromTop (4);
    customTp.setBounds (custom.removeFromTop (26).withTrimmedLeft (54));
}

void LoudnessAnalyzerEditor::timerCallback()
{
    const int count = proc.engine.histCount.load (std::memory_order_acquire);
    const int w = proc.engine.histWrite.load (std::memory_order_acquire);
    histM.resize ((size_t) count); histS.resize ((size_t) count);
    for (int i = 0; i < count; ++i)
    {
        const int idx = (w - count + i + xaza::lufs::Engine::historySize) % xaza::lufs::Engine::historySize;
        histM[(size_t) i] = proc.engine.histM[(size_t) idx].load (std::memory_order_relaxed);
        histS[(size_t) i] = proc.engine.histS[(size_t) idx].load (std::memory_order_relaxed);
    }
    const bool custom = (int) proc.state.getRawParameterValue ("target")->load() == (int) xaza::lufs::targets.size() - 1;
    customLufs.setEnabled (custom); customTp.setEnabled (custom);
    repaint();
}

void LoudnessAnalyzerEditor::paint (Graphics& g)
{
    using namespace xazaui;
    const auto& r = proc.engine.readings;
    const double I = r.integrated.load(), M = r.momentary.load(), S = r.shortTerm.load(), LRA = r.range.load(),
                 TP = r.truePeakDb.load(), SP = r.samplePeakDb.load(), MM = r.maxMomentary.load(), MS = r.maxShortTerm.load(),
                 TPs = r.truePeakShortDb.load(), secs = r.seconds.load();
    const auto t = proc.currentTarget();

    g.fillAll (background);
    g.addTransform (content.getTransform());
    g.setColour (text); g.setFont (FontOptions (19.0f, Font::bold));
    g.drawText ("XAZA LOUDNESS ANALYZER", 16, 8, 360, 24, Justification::centredLeft);
    g.setColour (green); g.setFont (FontOptions (10.0f));
    g.drawText ("XAZAINSPAIN AUDIO TECHNOLOGIES", 16, 30, 300, 14, Justification::centredLeft);
    g.setColour (dim); g.setFont (FontOptions (11.0f));
    g.drawText ("BS.1770 / R128  |  0 latency", 300, 20, 200, 16, Justification::centredLeft);
    g.setColour (panelEdge); g.drawHorizontalLine (56, 0.0f, (float) designW);

    auto box = [&] (Rectangle<int> a) { g.setColour (panel); g.fillRoundedRectangle (a.toFloat(), 4.0f); g.setColour (panelEdge); g.drawRoundedRectangle (a.toFloat(), 4.0f, 1.0f); };

    // main readouts
    box (mainArea);
    auto m = mainArea.reduced (14, 10);
    g.setColour (dim); g.setFont (FontOptions (12.0f, Font::bold));
    g.drawText ("INTEGRATED", m.removeFromTop (16), Justification::centredLeft);
    g.setColour (I > -199.0 ? text : dim); g.setFont (FontOptions (64.0f, Font::bold));
    auto big = m.removeFromTop (70);
    g.drawText (fmt (I, 1), big, Justification::centredLeft);
    g.setColour (dim); g.setFont (FontOptions (16.0f));
    g.drawText ("LUFS", big.withTrimmedLeft (200), Justification::centredLeft);
    m.removeFromTop (8);
    struct Item { const char* name; String value; Colour c; };
    const Item items[] = {
        { "MOMENTARY", fmt (M, 1, "LUFS"), text }, { "SHORT-TERM", fmt (S, 1, "LUFS"), text }, { "RANGE (LRA)", fmt (LRA, 1, "LU"), text },
        { "MAX MOMENTARY", fmt (MM, 1, "LUFS"), dim.brighter (0.3f) }, { "MAX SHORT-TERM", fmt (MS, 1, "LUFS"), dim.brighter (0.3f) }, { "PLR", (TP > -199.0 && I > -199.0) ? String (TP - I, 1) + " LU" : String ("--"), text },
        { "TRUE PEAK MAX", fmt (TP, 1, "dBTP"), TP > t.truePeakDb ? red : text }, { "SAMPLE PEAK MAX", fmt (SP, 1, "dBFS"), text },
        { "TIME", String ((int) secs / 60) + ":" + String ((int) secs % 60).paddedLeft ('0', 2), text } };
    const int cw = m.getWidth() / 3, ch = 52;
    for (int k = 0; k < 9; ++k)
    {
        auto cell = Rectangle<int> (m.getX() + (k % 3) * cw, m.getY() + (k / 3) * ch, cw - 8, ch - 6);
        g.setColour (background); g.fillRoundedRectangle (cell.toFloat(), 3.0f);
        g.setColour (dim); g.setFont (FontOptions (10.0f, Font::bold));
        g.drawText (items[k].name, cell.reduced (8, 4), Justification::topLeft);
        g.setColour (items[k].c); g.setFont (FontOptions (19.0f, Font::bold));
        g.drawText (items[k].value, cell.reduced (8, 4), Justification::bottomLeft);
    }

    // target
    box (targetArea);
    auto ta = targetArea.reduced (12, 10);
    g.setColour (dim); g.setFont (FontOptions (12.0f, Font::bold));
    g.drawText ("TARGET", ta.removeFromTop (16), Justification::centredLeft);
    g.setColour (green); g.setFont (FontOptions (15.0f, Font::bold));
    g.drawText (String (t.name) + ":  " + String (t.lufs, 1) + " LUFS / " + String (t.truePeakDb, 1) + " dBTP", ta.removeFromTop (24), Justification::centredLeft);
    ta.removeFromTop (8);
    const bool have = I > -199.0;
    const double diff = have ? I - t.lufs : 0.0;
    const double gain = xaza::lufs::suggestedGainDb (I, TP, t.lufs, t.truePeakDb);
    g.setColour (dim); g.setFont (FontOptions (11.0f));
    g.drawText ("DIFFERENCE TO TARGET", ta.removeFromTop (14), Justification::centredLeft);
    g.setColour (! have ? dim : std::abs (diff) <= 1.0 ? green : warn); g.setFont (FontOptions (28.0f, Font::bold));
    g.drawText (have ? (diff >= 0 ? "+" : "") + String (diff, 1) + " LU" : String ("--"), ta.removeFromTop (34), Justification::centredLeft);
    g.setColour (dim); g.setFont (FontOptions (11.0f));
    g.drawText ("GAIN TO TARGET (without limiting)", ta.removeFromTop (14), Justification::centredLeft);
    g.setColour (have ? text : dim); g.setFont (FontOptions (22.0f, Font::bold));
    g.drawText (have ? (gain >= 0 ? "+" : "") + String (gain, 1) + " dB" : String ("--"), ta.removeFromTop (28), Justification::centredLeft);
    g.setColour (dim); g.setFont (FontOptions (11.0f));
    const bool tpOver = TP > t.truePeakDb;
    g.drawText ("TRUE PEAK", ta.removeFromTop (14), Justification::centredLeft);
    g.setColour (TP <= -199.0 ? dim : tpOver ? red : green); g.setFont (FontOptions (16.0f, Font::bold));
    g.drawText (TP <= -199.0 ? String ("--") : tpOver ? "OVER by " + String (TP - t.truePeakDb, 1) + " dB" : String ("OK"), ta.removeFromTop (22), Justification::centredLeft);
    g.setColour (dim); g.setFont (FontOptions (10.0f));
    g.drawText ("LUFS", targetArea.getX() + 12, customLufs.getY(), 50, 26, Justification::centredLeft);
    g.drawText ("dBTP", targetArea.getX() + 12, customTp.getY(), 50, 26, Justification::centredLeft);

    // bar meters: M, S (-40 .. 0 LUFS) and short-window true peak (-40 .. +3 dB)
    box (meterArea);
    auto ma = meterArea.reduced (12, 10);
    const auto labels = ma.removeFromBottom (16);
    const float lo = -40.0f, hi = 0.0f;
    auto bar = [&] (int k, double v, double vlo, double vhi, Colour c, const char* name)
    {
        const int bw = ma.getWidth() / 3;
        auto b = Rectangle<int> (ma.getX() + k * bw + 8, ma.getY(), bw - 16, ma.getHeight()).toFloat();
        g.setColour (background); g.fillRect (b);
        const float norm = jlimit (0.0f, 1.0f, (float) ((v - vlo) / (vhi - vlo)));
        g.setColour (c); g.fillRect (b.withTrimmedTop (b.getHeight() * (1.0f - norm)));
        g.setColour (dim); g.setFont (FontOptions (10.0f, Font::bold));
        g.drawText (name, Rectangle<int> ((int) b.getX() - 6, labels.getY(), (int) b.getWidth() + 12, 16), Justification::centred);
        return b;
    };
    const auto bm = bar (0, M, lo, hi, green.withAlpha (0.8f), "M");
    bar (1, S, lo, hi, green, "S");
    const auto bt = bar (2, TPs, -40.0, 3.0, TPs > t.truePeakDb ? red : warn.withAlpha (0.8f), "TP");
    const float ty = bm.getBottom() - bm.getHeight() * jlimit (0.0f, 1.0f, (float) ((t.lufs - lo) / (hi - lo)));
    g.setColour (text); g.drawHorizontalLine ((int) ty, bm.getX() - 4, bt.getX() - 4);
    const float tpy = bt.getBottom() - bt.getHeight() * jlimit (0.0f, 1.0f, (float) ((t.truePeakDb + 40.0) / 43.0));
    g.drawHorizontalLine ((int) tpy, bt.getX() - 4, bt.getRight() + 4);

    // history (short-term thick, momentary thin), whole measurement up to 10 minutes
    box (historyArea);
    auto ha = historyArea.reduced (40, 12).toFloat().withTrimmedRight (-28.0f);
    const float hlo = -50.0f, hhi = 0.0f;
    auto toY = [&] (double v) { return jmap (jlimit (hlo, hhi, (float) v), hlo, hhi, ha.getBottom(), ha.getY()); };
    g.setFont (FontOptions (10.0f));
    for (float db = hlo; db <= hhi; db += 10.0f)
    {
        g.setColour (panelEdge); g.drawHorizontalLine ((int) toY (db), ha.getX(), ha.getRight());
        g.setColour (dim); g.drawText (String ((int) db), (int) ha.getX() - 34, (int) toY (db) - 6, 28, 12, Justification::centredRight);
    }
    g.setColour (text.withAlpha (0.6f));
    const float tyh = toY (t.lufs);
    for (float x = ha.getX(); x < ha.getRight(); x += 8.0f) g.drawLine (x, tyh, x + 4.0f, tyh, 1.0f);
    const int n = (int) histS.size();
    if (n > 1)
    {
        const int span = jmax (600, n);   // at least 60 s on screen
        auto xOf = [&] (int i) { return ha.getX() + ha.getWidth() * (float) (i + span - n) / (float) (span - 1); };
        Path pm, ps; bool sm = false, ss = false;
        for (int i = 0; i < n; ++i)
        {
            if (histM[(size_t) i] > -199.0f) { const Point<float> p (xOf (i), toY (histM[(size_t) i])); if (! sm) { pm.startNewSubPath (p); sm = true; } else pm.lineTo (p); }
            if (histS[(size_t) i] > -199.0f) { const Point<float> p (xOf (i), toY (histS[(size_t) i])); if (! ss) { ps.startNewSubPath (p); ss = true; } else ps.lineTo (p); }
        }
        g.setColour (dim.withAlpha (0.7f)); g.strokePath (pm, PathStrokeType (1.0f));
        g.setColour (green); g.strokePath (ps, PathStrokeType (2.0f));
        g.setColour (dim); g.drawText (String (span / 10) + " s", historyArea.reduced (10, 6), Justification::bottomLeft);
    }
    g.setColour (dim); g.setFont (FontOptions (11.0f));
    g.drawText ("HISTORY  short-term (green), momentary (grey), target (dashed)", historyArea.reduced (40, 4), Justification::topLeft);
}
