#include "PluginEditor.h"

using namespace juce;


void BalanceDisplay::refresh()
{
    bands = proc.engine.numBandsUsed.load();
    open = proc.engine.gateOpen.load();
    if (bands < 2)   // not prepared yet (no audio device): show the target alone
    {
        bands = xaza::tonal::maxBands;
        const float tilt = proc.state.getRawParameterValue ("tilt")->load();
        for (int b = 0; b < bands; ++b)
        {
            tgt[(size_t) b] = meas[(size_t) b] = tilt * (float) std::log2 (xaza::tonal::bandCentre (b) / xaza::tonal::bandCentre (15));
            app[(size_t) b] = 0.0f;
        }
        repaint();
        return;
    }
    for (int b = 0; b < bands; ++b)
    {
        meas[(size_t) b] = proc.engine.measuredDb[(size_t) b].load (std::memory_order_relaxed);
        tgt[(size_t) b] = proc.engine.targetDb[(size_t) b].load (std::memory_order_relaxed);
        app[(size_t) b] = proc.engine.appliedDb[(size_t) b].load (std::memory_order_relaxed);
    }
    repaint();
}

void BalanceDisplay::paint (Graphics& g)
{
    using namespace xazaui;
    XAZA_SCREEN;
    auto r = getLocalBounds().toFloat().reduced (0, 4);
    xazaui::screenFill (g, getLocalBounds());
    if (bands < 2) return;
    const float range = 18.0f;   // +-18 dB
    auto y = [&] (float db) { return r.getCentreY() - jlimit (-range, range, db) / range * (r.getHeight() * 0.5f); };
    auto xc = [&] (int b) { return r.getX() + (b + 0.5f) * r.getWidth() / (float) bands; };
    g.setFont (xazaui::uiFont (9.0f));
    for (float db : { -12.0f, -6.0f, 0.0f, 6.0f, 12.0f })
    {
        g.setColour (db == 0.0f ? panelEdge.brighter (0.3f) : panelEdge); g.drawHorizontalLine ((int) y (db), r.getX(), r.getRight());
        g.setColour (dim); g.drawText ((db > 0 ? "+" : "") + String (db, 0), (int) r.getRight() - 28, (int) y (db) - 10, 26, 10, Justification::centredRight);
    }
    for (int b = 0; b < bands; ++b)
    {
        const double f = xaza::tonal::bandCentre (b);
        if (b % 3 == 1) { g.setColour (dim); g.drawText (f >= 10000.0 ? String (roundToInt (f / 1000.0)) + "k" : (f >= 1000.0 ? String (roundToInt (f / 100.0) / 10.0) + "k" : String (roundToInt (f))), (int) xc (b) - 20, (int) r.getBottom() - 12, 40, 10, Justification::centred); }
        const float bw = r.getWidth() / (float) bands * 0.62f;
        const float y0 = y (tgt[(size_t) b]), y1 = y (meas[(size_t) b]);
        g.setColour ((open ? dim : dim.darker (0.5f)).withAlpha (0.55f));
        g.fillRect (xc (b) - bw * 0.5f, std::min (y0, y1), bw, std::max (1.5f, std::abs (y1 - y0)));
    }
    Path t, a;
    for (int b = 0; b < bands; ++b)
    {
        if (b == 0) { t.startNewSubPath (xc (b), y (tgt[0])); a.startNewSubPath (xc (b), y (app[0])); }
        else { t.lineTo (xc (b), y (tgt[(size_t) b])); a.lineTo (xc (b), y (app[(size_t) b])); }
    }
    g.setColour (green.withAlpha (0.8f)); g.strokePath (t, PathStrokeType (1.5f));
    g.setColour (warn); g.strokePath (a, PathStrokeType (2.0f));
    g.setColour (dim); g.setFont (xazaui::uiFont (10.0f));
    g.drawText (open ? "analysing" : "gate closed / waiting for signal", getLocalBounds().reduced (6, 2).removeFromTop (14), Justification::centredLeft);
}

TonalBalanceEditor::TonalBalanceEditor (TonalBalanceProcessor& p) : AudioProcessorEditor (p), proc (p), display (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);
    content.addAndMakeVisible (visual);
    content.addAndMakeVisible (assist);
    content.addAndMakeVisible (display);
    display.setTooltip ("Bars: how far each 1/3 octave of the long-term spectrum is from the target. Straight line: target tilt. Curve: correction applied now (dB).");

    preset.setTextWhenNothingSelected ("Presets");
    int id = 1; for (const auto& f : TonalBalanceProcessor::factoryPresets()) preset.addItem (f.name, id++);
    preset.onChange = [this] { proc.applyFactoryPreset (preset.getSelectedId() - 1); };
    content.addAndMakeVisible (preset);

    const char* ids[] = { "amount", "tilt", "boost", "cut", "speed", "resolution", "low", "high", "gate", "mix", "output" };
    const char* names[] = { "AMOUNT", "TARGET TILT", "MAX BOOST", "MAX CUT", "SPEED", "RESOLUTION", "LOW", "HIGH", "GATE", "MIX", "OUTPUT" };
    const char* tips[] = { "How much of the difference to the target is corrected.",
                           "Target slope of the 1/3-octave band levels: 0 = pink noise, negative = darker. Only the shape is corrected, not the level.",
                           "Largest boost at any frequency.",
                           "Largest cut at any frequency.",
                           "Averaging time of the analysis (longer = steadier, slower to follow the song).",
                           "Smoothing of the correction across frequency, in octaves (wider = broader, gentler moves).",
                           "Lowest frequency corrected (4th-order edge).",
                           "Highest frequency corrected (4th-order edge).",
                           "Below this level the analysis freezes, so silence and fades do not move the curve.",
                           "Parallel blend with the dry signal (delay-aligned).",
                           "Output gain." };
    for (size_t k = 0; k < knobs.size(); ++k)
    {
        auto& kn = knobs[k];
        kn.name = names[k];
        kn.s.setTextBoxStyle (Slider::TextBoxBelow, false, 74, 18);
        kn.s.setTooltip (tips[k]);
        kn.att = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.state, ids[k], kn.s);
        content.addAndMakeVisible (kn.s);
    }
    holdAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.state, "hold", hold);
    hold.setTooltip ("Freeze the current correction (stops learning).");
    content.addAndMakeVisible (hold);
    deltaAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.state, "delta", delta);
    delta.setTooltip ("Listen only to what the correction adds or removes.");
    content.addAndMakeVisible (delta);

    content.sendLookAndFeelChange();   // value boxes are created before the skin is known
    setResizable (true, true);
    setResizeLimits (fullW * 6 / 10, fullH * 6 / 10, fullW * 2, fullH * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) fullW / fullH);
    setSize (fullW, fullH);
    startTimerHz (30);
}

TonalBalanceEditor::~TonalBalanceEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void TonalBalanceEditor::resized()
{
    content.setBounds (0, 0, fullW, fullH);
    assist.setBounds ({});   // not part of the arrangement
    content.setTransform (AffineTransform::scale ((float) getWidth() / fullW, (float) getHeight() / fullH));
    auto header = Rectangle<int> (0, 0, designW, 56).reduced (16, 14);
    preset.setBounds (header.removeFromRight (200));
    header.removeFromRight (12);
    delta.setBounds (header.removeFromRight (70));
    header.removeFromRight (8);
    hold.setBounds (header.removeFromRight (70));

    auto body = Rectangle<int> (0, 56, designW, designH - 56).reduced (16, 12);
    auto controls = body.removeFromBottom (240);
    body.removeFromBottom (12);
    dispBox = body;
    display.setBounds (dispBox.reduced (10).withTrimmedTop (16));
    mainBox = controls.removeFromLeft (360); controls.removeFromLeft (12);
    outBox = controls.removeFromRight (170); controls.removeFromRight (12);
    timeBox = controls.removeFromLeft (170); controls.removeFromLeft (12);
    rangeBox = controls;

    auto place = [this] (int k, Rectangle<int> r) { r.removeFromTop (16); knobs[(size_t) k].s.setBounds (r); };
    auto row = [&] (Rectangle<int> box, std::initializer_list<int> ks)
    {
        auto b = box.reduced (10).withTrimmedTop (18);
        const int cw = b.getWidth() / (int) ks.size();
        for (int k : ks) place (k, b.removeFromLeft (cw).reduced (3, 6));
    };
    row (mainBox, { 0, 1, 2, 3 });
    row (timeBox, { 4, 5 });
    row (rangeBox, { 6, 7, 8 });
    row (outBox, { 9, 10 });
    visual.place (content, Rectangle<int> (0, 56, designW, designH - 56).reduced (16, 12), { &dispBox, &mainBox, &timeBox, &rangeBox, &outBox });
    assist.place (16, fullH - assist.height, fullW - 32);
}

void TonalBalanceEditor::timerCallback()
{
    auto fall = [] (float c, float v) { return v >= c ? v : jmax (v, c - 1.5f); };
    inPk = fall (inPk, proc.engine.inputPeakDb.load());
    outPk = fall (outPk, proc.engine.outputPeakDb.load());
    display.refresh();
    repaint();
}

void TonalBalanceEditor::paint (Graphics& g)
{
    using namespace xazaui;
    g.addTransform (content.getTransform());
    lnf.paintFace (g, content, fullW, fullH, 300);
    g.setColour (faceInk); g.setFont (xazaui::uiFont (11.0f));
    const double ms = 1000.0 * proc.getLatencySamples() / jmax (1.0, proc.getSampleRate());
    g.drawText ("adaptive tonal balance  |  latency " + String (proc.getLatencySamples()) + " smp (" + String (ms, 1) + " ms)", 300, 12, 320, 14, Justification::centredLeft);
    auto pk = [] (float v) { return v <= -119.0f ? String ("-inf") : String (v, 1); };
    g.drawText ("IN " + pk (inPk) + "  OUT " + pk (outPk) + " dBFS", 300, 28, 300, 14, Justification::centredLeft);

    auto box = [&] (Rectangle<int> a, const char* title)
    {
        panelBox (g, a, title);
    };
    box (dispBox, "BALANCE vs TARGET (1/3 octave)");
    box (mainBox, "CORRECTION");
    box (timeBox, "ANALYSIS");
    box (rangeBox, "FREQUENCY RANGE");
    box (outBox, "OUTPUT");
    for (size_t k = 0; k < knobs.size(); ++k)
    {
        g.setColour (k < 2 ? text : dim); g.setFont (xazaui::uiFont (k < 2 ? 13.0f : 11.0f, Font::bold));
        g.drawText (knobs[k].name, knobs[k].s.getBounds().withHeight (16).translated (0, -16), Justification::centred);
    }
}
