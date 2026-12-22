#include "PluginEditor.h"

using namespace juce;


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
    content.addAndMakeVisible (visual);
    content.addAndMakeVisible (assist);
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

    content.sendLookAndFeelChange();   // value boxes are created before the skin is known
    setResizable (true, true);
    setResizeLimits (fullW * 6 / 10, fullH * 6 / 10, fullW * 2, fullH * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) fullW / fullH);
    setSize (fullW, fullH);
    startTimerHz (20);
}

LoudnessAnalyzerEditor::~LoudnessAnalyzerEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void LoudnessAnalyzerEditor::resized()
{
    content.setBounds (0, 0, fullW, fullH);
    assist.setBounds ({});   // not part of the arrangement
    content.setTransform (AffineTransform::scale ((float) getWidth() / fullW, (float) getHeight() / fullH));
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
    visual.place (content, Rectangle<int> (0, 56, designW, designH - 56).reduced (16, 10), { &mainArea, &targetArea, &meterArea, &historyArea });
    assist.place (16, fullH - assist.height, fullW - 32);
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

    g.addTransform (content.getTransform());
    lnf.paintFace (g, content, fullW, fullH, 300);
    g.setColour (faceInk); g.setFont (xazaui::uiFont (11.0f));
    g.drawText ("BS.1770 / R128  |  0 latency", 300, 20, 200, 16, Justification::centredLeft);

    auto box = [&] (Rectangle<int> a) { panelBox (g, a); };

    // main readouts
    box (mainArea);
    auto m = mainArea.reduced (14, 10);
    g.setColour (dim); g.setFont (xazaui::uiFont (12.0f, Font::bold));
    g.drawText ("INTEGRATED", m.removeFromTop (16), Justification::centredLeft);
    g.setColour (I > -199.0 ? text : dim); g.setFont (xazaui::uiFont (64.0f, Font::bold));
    auto big = m.removeFromTop (70);
    g.drawText (fmt (I, 1), big, Justification::centredLeft);
    g.setColour (dim); g.setFont (xazaui::uiFont (16.0f));
    g.drawText ("LUFS", big.withTrimmedLeft (200), Justification::centredLeft);
    m.removeFromTop (8);
    struct Item { const char* name; String value; Colour c; };
    const Item items[] = {
        { "MOMENTARY", fmt (M, 1, "LUFS"), text }, { "SHORT-TERM", fmt (S, 1, "LUFS"), text }, { "RANGE (LRA)", fmt (LRA, 1, "LU"), text },
        { "MAX MOMENTARY", fmt (MM, 1, "LUFS"), dim }, { "MAX SHORT-TERM", fmt (MS, 1, "LUFS"), dim }, { "PLR", (TP > -199.0 && I > -199.0) ? String (TP - I, 1) + " LU" : String ("--"), text },
        { "TRUE PEAK MAX", fmt (TP, 1, "dBTP"), TP > t.truePeakDb ? red : text }, { "SAMPLE PEAK MAX", fmt (SP, 1, "dBFS"), text },
        { "TIME", String ((int) secs / 60) + ":" + String ((int) secs % 60).paddedLeft ('0', 2), text } };
    const int cw = m.getWidth() / 3, ch = 52;
    for (int k = 0; k < 9; ++k)
    {
        auto cell = Rectangle<int> (m.getX() + (k % 3) * cw, m.getY() + (k / 3) * ch, cw - 8, ch - 6);
        g.setColour (background); g.fillRoundedRectangle (cell.toFloat(), 3.0f);
        g.setColour (dim); g.setFont (xazaui::uiFont (10.0f, Font::bold));
        g.drawText (items[k].name, cell.reduced (8, 4), Justification::topLeft);
        g.setColour (items[k].c); g.setFont (xazaui::uiFont (19.0f, Font::bold));
        g.drawText (items[k].value, cell.reduced (8, 4), Justification::bottomLeft);
    }

    // target
    box (targetArea);
    auto ta = targetArea.reduced (12, 10);
    g.setColour (dim); g.setFont (xazaui::uiFont (12.0f, Font::bold));
    g.drawText ("TARGET", ta.removeFromTop (16), Justification::centredLeft);
    g.setColour (green); g.setFont (xazaui::uiFont (15.0f, Font::bold));
    g.drawText (String (t.name) + ":  " + String (t.lufs, 1) + " LUFS / " + String (t.truePeakDb, 1) + " dBTP", ta.removeFromTop (24), Justification::centredLeft);
    ta.removeFromTop (8);
    const bool have = I > -199.0;
    const double diff = have ? I - t.lufs : 0.0;
    const double gain = xaza::lufs::suggestedGainDb (I, TP, t.lufs, t.truePeakDb);
    g.setColour (dim); g.setFont (xazaui::uiFont (11.0f));
    g.drawText ("DIFFERENCE TO TARGET", ta.removeFromTop (14), Justification::centredLeft);
    g.setColour (! have ? dim : std::abs (diff) <= 1.0 ? green : warn); g.setFont (xazaui::uiFont (28.0f, Font::bold));
    g.drawText (have ? (diff >= 0 ? "+" : "") + String (diff, 1) + " LU" : String ("--"), ta.removeFromTop (34), Justification::centredLeft);
    g.setColour (dim); g.setFont (xazaui::uiFont (11.0f));
    g.drawText ("GAIN TO TARGET (without limiting)", ta.removeFromTop (14), Justification::centredLeft);
    g.setColour (have ? text : dim); g.setFont (xazaui::uiFont (22.0f, Font::bold));
    g.drawText (have ? (gain >= 0 ? "+" : "") + String (gain, 1) + " dB" : String ("--"), ta.removeFromTop (28), Justification::centredLeft);
    g.setColour (dim); g.setFont (xazaui::uiFont (11.0f));
    const bool tpOver = TP > t.truePeakDb;
    g.drawText ("TRUE PEAK", ta.removeFromTop (14), Justification::centredLeft);
    g.setColour (TP <= -199.0 ? dim : tpOver ? red : green); g.setFont (xazaui::uiFont (16.0f, Font::bold));
    g.drawText (TP <= -199.0 ? String ("--") : tpOver ? "OVER by " + String (TP - t.truePeakDb, 1) + " dB" : String ("OK"), ta.removeFromTop (22), Justification::centredLeft);
    g.setColour (dim); g.setFont (xazaui::uiFont (10.0f));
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
        xazaui::screenFill (g, b);
        const float norm = jlimit (0.0f, 1.0f, (float) ((v - vlo) / (vhi - vlo)));
        g.setColour (c); g.fillRect (b.withTrimmedTop (b.getHeight() * (1.0f - norm)));
        g.setColour (dim); g.setFont (xazaui::uiFont (10.0f, Font::bold));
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
    g.setFont (xazaui::uiFont (10.0f));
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
        xazaui::strokeTrace (g, ps, green, 2.0f);
        g.setColour (dim); g.drawText (String (span / 10) + " s", historyArea.reduced (10, 6), Justification::bottomLeft);
    }
    g.setColour (dim); g.setFont (xazaui::uiFont (11.0f));
    xazaui::keyText (g, "HISTORY  *short-term*, momentary (thin), target (dashed)", historyArea.reduced (40, 4).toFloat(), Justification::topLeft, { green });
}
