#include "PluginEditor.h"

using namespace juce;


DualStageCompEditor::DualStageCompEditor (DualStageCompProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);
    content.addAndMakeVisible (visual);
    content.addAndMakeVisible (assist);
    setupKnob (s1Thr, "s1Threshold", "S1 THRESH", "Stage 1 (slow, RMS, 2:1, 12 dB knee): threshold. Recovery is quick after short peaks and slow after long loud passages.");
    setupKnob (s2Thr, "s2Threshold", "S2 THRESH", "Stage 2 (fast, peak, after stage 1): threshold.");
    setupKnob (s2Ratio, "s2Ratio", "S2 RATIO", "Stage 2 ratio: 1.2, 1.5, 2, 3, 4 or 6 to 1 (3 dB knee).");
    setupKnob (s2Att, "s2Attack", "S2 ATTACK", "Stage 2 attack time constant.");
    setupKnob (s2Rel, "s2Release", "S2 RELEASE", "Stage 2 release time constant.");
    setupKnob (output, "output", "OUTPUT", "Gain after both stages and the colour.");
    setupKnob (mix, "mix", "MIX", "Parallel compression against the dry signal delayed by the same latency.");
    setupToggle (s1On, "s1On", "STAGE 1", "Stage 1 on / off (20 ms fade).");
    setupToggle (s2On, "s2On", "STAGE 2", "Stage 2 on / off (20 ms fade).");
    setupChoice (colour, "colour", "Output colour: Clean, Warm (mostly even harmonics) or Iron (odd harmonics), 4x oversampled, DC removed.");
    setupChoice (stereo, "stereo", "Link: both channels follow the louder one. M/S: Mid and Side compressed separately.");
    int id = 1;
    for (const auto& fp : DualStageCompProcessor::factoryPresets()) presets.addItem (fp.name, id++);
    presets.setTextWhenNothingSelected ("Factory presets");
    presets.onChange = [this] { proc.applyFactoryPreset (presets.getSelectedId() - 1); };
    content.addAndMakeVisible (presets);

    content.sendLookAndFeelChange();   // value boxes are created before the skin is known
    setResizable (true, true);
    setResizeLimits (fullW * 6 / 10, fullH * 6 / 10, fullW * 2, fullH * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) fullW / fullH);
    setSize (fullW, fullH);
    startTimerHz (30);
}

DualStageCompEditor::~DualStageCompEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void DualStageCompEditor::setupKnob (Knob& k, const char* id, const char* name, const char* tip)
{
    k.slider.setTextBoxStyle (Slider::TextBoxBelow, false, 80, 18);
    k.slider.setTooltip (tip);
    k.label.setText (name, dontSendNotification);
    k.label.setJustificationType (Justification::centred);
    k.label.setFont (xazaui::uiFont (11.0f, Font::bold));
    content.addAndMakeVisible (k.slider);
    content.addAndMakeVisible (k.label);
    k.attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.state, id, k.slider);
}

void DualStageCompEditor::setupToggle (Toggle& t, const char* id, const char* name, const char* tip)
{
    t.button.setButtonText (name);
    t.button.setTooltip (tip);
    content.addAndMakeVisible (t.button);
    t.attachment = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.state, id, t.button);
}

void DualStageCompEditor::setupChoice (Choice& c, const char* id, const char* tip)
{
    if (auto* p = dynamic_cast<AudioParameterChoice*> (proc.state.getParameter (id)))
        c.box.addItemList (p->choices, 1);
    c.box.setTooltip (tip);
    content.addAndMakeVisible (c.box);
    c.attachment = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (proc.state, id, c.box);
}

void DualStageCompEditor::resized()
{
    content.setBounds (0, 0, fullW, fullH);
    assist.setBounds ({});   // not part of the arrangement
    content.setTransform (AffineTransform::scale ((float) getWidth() / fullW, (float) getHeight() / fullH));

    auto header = Rectangle<int> (0, 0, designW, 56).reduced (16, 12);
    presets.setBounds (header.removeFromRight (210));
    header.removeFromRight (10);
    stereo.box.setBounds (header.removeFromRight (90));
    header.removeFromRight (8);
    colour.box.setBounds (header.removeFromRight (100));

    auto body = Rectangle<int> (0, 56, designW, designH - 56).reduced (16, 10);
    auto left = body.removeFromLeft (360);
    curveArea = left.removeFromTop (300);
    left.removeFromTop (8);
    historyArea = left;
    body.removeFromLeft (14);

    auto placeKnob = [] (Knob& k, Rectangle<int> r) { k.label.setBounds (r.removeFromTop (16)); k.slider.setBounds (r); };
    Knob* grid[2][4] = { { &s1Thr, &s2Thr, &s2Ratio, &s2Att }, { &s2Rel, &output, &mix, nullptr } };
    const int kw = body.getWidth() / 4, kh = 112;
    for (int r = 0; r < 2; ++r)
    {
        auto row = body.removeFromTop (kh);
        for (int c = 0; c < 4; ++c)
        {
            auto cell = row.removeFromLeft (kw).reduced (4, 2);
            if (grid[r][c] != nullptr) placeKnob (*grid[r][c], cell);
            else { cell.removeFromTop (18); s1On.button.setBounds (cell.removeFromTop (32).reduced (8, 2)); cell.removeFromTop (8); s2On.button.setBounds (cell.removeFromTop (32).reduced (8, 2)); }
        }
    }
    body.removeFromTop (10);
    meterArea = body;
    visual.place (content, Rectangle<int> (0, 56, designW, designH - 56).reduced (16, 10), { &curveArea, &historyArea, &meterArea });
    assist.place (16, fullH - assist.height, fullW - 32);
}

void DualStageCompEditor::timerCallback()
{
    auto& m = proc.meters();
    auto fall = [] (float current, float v) { return v >= current ? v : jmax (v, current - 1.5f); };
    inPeak = fall (inPeak, m.inputPeakDb.load());
    outPk = fall (outPk, m.outputPeakDb.load());
    detDb = m.detectorDb.load();
    gr1 = m.stage1GrDb.load(); gr2 = m.stage2GrDb.load();
    const float g = m.gainReductionDb.load();
    gr = g <= gr ? g : jmin (0.0f, gr + 0.75f);
    if (g < grHold || --grHoldFrames <= 0) { grHold = g; grHoldFrames = 60; }
    needle += (1.0f - std::exp (-1.0f / (30.0f * 0.3f))) * (g - needle);   // 300 ms integration at 30 frames/s
    const int w = proc.historyWrite.load (std::memory_order_acquire);
    for (int i = 0; i < DualStageCompProcessor::historySize; ++i)
    {
        const auto& h = proc.history[(size_t) ((w + i) % DualStageCompProcessor::historySize)];
        hist[(size_t) i] = { h.inDb.load (std::memory_order_relaxed), h.outDb.load (std::memory_order_relaxed), h.grDb.load (std::memory_order_relaxed) };
    }
    repaint();
}

void DualStageCompEditor::paint (Graphics& g)
{
    using namespace xazaui;
    g.addTransform (content.getTransform());
    lnf.paintFace (g, content, fullW, fullH, 300);
    g.setColour (faceInk); g.setFont (xazaui::uiFont (11.0f));
    g.drawText ("latency " + String (proc.latencySamples()) + " samples", 300, 20, 160, 16, Justification::centredLeft);

    // static curve: input dB (x) -> output dB (y), -60 .. +6, with the live detector level
    auto ca = curveArea.toFloat();
    {
    XAZA_SCREEN;
    screenBox (g, ca);
    const auto in = ca.reduced (28.0f, 14.0f).withTrimmedRight (-14.0f);
    const float lo = -60.0f, hi = 6.0f;
    auto toX = [&] (double db) { return jmap ((float) db, lo, hi, in.getX(), in.getRight()); };
    auto toY = [&] (double db) { return jmap (jlimit (lo, hi, (float) db), lo, hi, in.getBottom(), in.getY()); };
    g.setFont (xazaui::uiFont (10.0f));
    for (float db = -60.0f; db <= 0.0f; db += 12.0f)
    {
        g.setColour (panelEdge);
        g.drawVerticalLine ((int) toX (db), in.getY(), in.getBottom());
        g.drawHorizontalLine ((int) toY (db), in.getX(), in.getRight());
        g.setColour (dim.withAlpha (0.7f));
        g.drawText (String ((int) db), (int) in.getX() - 28, (int) toY (db) - 6, 24, 12, Justification::centredRight);
    }
    g.setColour (dim.withAlpha (0.4f)); g.drawLine (toX (lo), toY (lo), toX (hi), toY (hi), 1.0f);
    const bool on1 = proc.state.getRawParameterValue ("s1On")->load() > 0.5f, on2 = proc.state.getRawParameterValue ("s2On")->load() > 0.5f;
    g.setColour (warn.withAlpha (0.5f));
    if (on1) g.drawVerticalLine ((int) toX (proc.state.getRawParameterValue ("s1Threshold")->load()), in.getY(), in.getBottom());
    if (on2) { g.setColour (red.withAlpha (0.5f)); g.drawVerticalLine ((int) toX (proc.state.getRawParameterValue ("s2Threshold")->load()), in.getY(), in.getBottom()); }
    Path curve;
    for (int i = 0; i <= 240; ++i)
    {
        const double x = lo + (hi - lo) * i / 240.0;
        const auto pt = Point<float> (toX (x), toY (proc.staticCurveDb (x)));
        if (i == 0) curve.startNewSubPath (pt); else curve.lineTo (pt);
    }
    xazaui::strokeTrace (g, curve, green, 2.2f);
    if (detDb > lo)
    {
        const double xIn = jmin ((double) detDb, (double) hi);   // stage 1 RMS detector level
        const auto dot = Point<float> (toX (xIn), toY (proc.staticCurveDb (xIn)));
        g.setColour (text); g.fillEllipse (Rectangle<float> (8, 8).withCentre (dot));
    }
    g.setColour (dim); g.setFont (xazaui::uiFont (11.0f));
    g.drawText ("STATIC CURVE, BOTH STAGES (dB in -> dB out)", ca.reduced (8).toNearestInt(), Justification::topLeft);
    g.setColour (text); g.setFont (xazaui::uiFont (20.0f, Font::bold));
    g.drawText (String (gr, 1) + " dB", ca.reduced (10, 22).toNearestInt(), Justification::topRight);
    g.setColour (dim); g.setFont (xazaui::uiFont (10.0f));
    g.drawText ("GR (max " + String (grHold, 1) + ")", ca.reduced (10, 46).toNearestInt(), Justification::topRight);
    }

    // gain reduction history
    auto ha = historyArea.toFloat();
    {
    XAZA_SCREEN;
    screenBox (g, ha);
    const auto hiA = ha.reduced (6.0f, 6.0f);
    const float bw = hiA.getWidth() / (float) hist.size();
    for (size_t i = 0; i < hist.size(); ++i)
    {
        const float d = jlimit (0.0f, 30.0f, -hist[i].gr) / 30.0f;
        if (d <= 0.0f) continue;
        g.setColour (red.withAlpha (0.85f));
        g.fillRect (hiA.getX() + bw * (float) i, hiA.getY(), jmax (1.0f, bw), d * hiA.getHeight());
    }
    g.setColour (dim); g.drawText ("GAIN REDUCTION (0..30 dB)", ha.reduced (8, 4).toNearestInt(), Justification::bottomLeft);
    }

    // meters
    auto ma = meterArea.toFloat();
    panelBox (g, ma);
    // gain-reduction instrument of this plug-in (300 ms integration); peak readouts on the side
    auto dial = ma.reduced (14.0f, 10.0f);
    auto side = dial.removeFromRight (118.0f); dial.removeFromRight (12.0f);
    reductionMeter (g, dial, needle, 20.0f, "GAIN REDUCTION (dB)");
    auto line = [&] (const String& name, float value)
    {
        auto r = side.removeFromTop (34.0f);
        g.setColour (dim); g.setFont (xazaui::uiFont (10.0f, Font::bold)); g.drawText (name, r.removeFromTop (13.0f), Justification::centredLeft);
        g.setColour (text); g.setFont (xazaui::uiFont (16.0f, Font::bold));
        g.drawText (value <= -119.0f ? String ("-inf") : String (value, 1) + " dB", r, Justification::centredLeft);
    };
    line ("IN PEAK", inPeak);
    line ("OUT PEAK", outPk);
    line ("GR STAGE 1", gr1);
    line ("GR STAGE 2", gr2);
}
