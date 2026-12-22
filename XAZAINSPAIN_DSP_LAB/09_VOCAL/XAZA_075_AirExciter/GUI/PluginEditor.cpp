#include "PluginEditor.h"

using namespace juce;


void ToneDisplay::paint (Graphics& g)
{
    using namespace xazaui;
    XAZA_SCREEN;
    auto r = getLocalBounds().toFloat();
    xazaui::screenFill (g, r);
    r = r.reduced (4, 6).withTrimmedBottom (12);
    auto xf = [&] (double f) { return r.getX() + (float) (std::log (f / 20.0) / std::log (1000.0)) * r.getWidth(); };
    auto yd = [&] (double db) { return jmap ((float) jlimit (-3.0, 15.0, db), -3.0f, 15.0f, r.getBottom(), r.getY()); };
    g.setFont (xazaui::uiFont (9.0f));
    for (double f : { 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0 })
    {
        g.setColour (panelEdge.withAlpha (0.6f)); g.drawVerticalLine ((int) xf (f), r.getY(), r.getBottom());
        g.setColour (dim); g.drawText (f >= 1000.0 ? String (roundToInt (f / 1000.0)) + "k" : String (roundToInt (f)), (int) xf (f) - 15, (int) r.getBottom() + 1, 30, 10, Justification::centred);
    }
    for (int db : { 0, 3, 6, 9, 12, 15 })
    {
        g.setColour (db == 0 ? dim.withAlpha (0.6f) : panelEdge.withAlpha (0.6f)); g.drawHorizontalLine ((int) yd (db), r.getX(), r.getRight());
        g.setColour (dim); g.drawText ((db > 0 ? "+" : "") + String (db), (int) r.getRight() - 26, (int) yd (db) + (db == 15 ? 1 : -10), 24, 10, Justification::centredRight);
    }
    const auto p = proc.readParams();
    const double fs = proc.getSampleRate() > 0 ? proc.getSampleRate() : 48000.0;
    auto curve = [&] (const xaza::axc::Gains& gn)
    {
        Path path;
        for (int i = 0; i <= 240; ++i)
        {
            const double f = 20.0 * std::pow (1000.0, i / 240.0);
            const float x = xf (f), y = yd (xaza::axc::responseDb (p, gn, std::min (f, 0.49 * fs), fs));
            if (i == 0) path.startNewSubPath (x, y); else path.lineTo (x, y);
        }
        return path;
    };
    Path fp = curve ({ p.midAirDb, p.highAirDb });
    Path dashed; const float dl[] = { 4.0f, 4.0f };
    PathStrokeType (1.0f).createDashedStroke (dashed, fp, dl, 2);
    g.setColour (dim); g.fillPath (dashed);
    Path np = curve ({ proc.engine.midNow.load(), proc.engine.highNow.load() });
    Path fill (np); fill.lineTo (r.getRight(), yd (0)); fill.lineTo (r.getX(), yd (0)); fill.closeSubPath();
    g.setColour (green.withAlpha (0.12f)); g.fillPath (fill);
    xazaui::strokeTrace (g, np, green, 2.0f);
    g.setColour (dim); g.setFont (xazaui::uiFont (10.0f));
    xazaui::keyText (g, "*boost applied now*   dashed: set boost (no back-off)" + String (p.harmonics > 0 ? "   + harmonics above 3 kHz" : ""),
                { r.getX() + 6, r.getY() + 2, 460, 12 }, Justification::centredLeft, { green });
}

void LevelMeter::paint (Graphics& g)
{
    using namespace xazaui;
    XAZA_SCREEN;
    auto r = getLocalBounds().toFloat();
    xazaui::screenFill (g, r);
    auto bar = r.removeFromLeft (34).reduced (6, 8);
    auto y = [&] (float db) { return jmap (jlimit (-60.0f, 0.0f, db), -60.0f, 0.0f, bar.getBottom(), bar.getY()); };
    g.setColour (panelEdge); g.fillRect (bar);
    const float lv = proc.engine.levelDb.load(), ref = proc.state.getRawParameterValue ("sensitivity")->load();
    g.setColour (green); g.fillRect (bar.withTop (y (lv)));
    g.setColour (warn); g.fillRect (bar.getX() - 4, y (ref) - 1, bar.getWidth() + 8, 2.0f);
    g.setFont (xazaui::uiFont (9.0f)); g.setColour (dim);
    for (int db : { 0, -20, -40, -60 }) g.drawText (String (db), (int) bar.getRight() + 2, (int) y ((float) db) - 5, 24, 10, Justification::centredLeft);
    auto t = r.withTrimmedLeft (30).reduced (4, 8);
    auto line = [&] (const String& a, const String& b, Colour c)
    {
        auto row = t.removeFromTop (34);
        g.setColour (dim); g.setFont (xazaui::uiFont (10.0f)); g.drawText (a, row.removeFromTop (14), Justification::centredLeft);
        g.setColour (c); g.setFont (xazaui::uiFont (15.0f, Font::bold)); g.drawText (b, row, Justification::centredLeft);
    };
    line ("BAND LEVEL", lv <= -119.0f ? String ("-inf") : String (lv, 1) + " dBFS", text);
    line ("SENSITIVITY", String (ref, 1) + " dBFS", warn);
    line ("BACK-OFF", String (roundToInt (proc.engine.reduction.load() * 100.0f)) + " %", green);
    line ("MID / HIGH NOW", String (proc.engine.midNow.load(), 1) + " / " + String (proc.engine.highNow.load(), 1) + " dB", text);
}

AirExciterEditor::AirExciterEditor (AirExciterProcessor& p) : AudioProcessorEditor (p), proc (p), display (p), meter (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);
    content.addAndMakeVisible (visual);
    content.addAndMakeVisible (assist);
    content.addAndMakeVisible (display);
    content.addAndMakeVisible (meter);
    display.setTooltip ("Solid line: boost applied now. Dashed: the boost as set, before the dynamic back-off.");
    meter.setTooltip ("High band RMS (above 4 kHz) against the sensitivity (marker). Above it, the boost backs off (up to Smooth, reached 12 dB above).");

    preset.setTextWhenNothingSelected ("Presets");
    int id = 1; for (const auto& f : AirExciterProcessor::factoryPresets()) preset.addItem (f.name, id++);
    preset.onChange = [this] { proc.applyFactoryPreset (preset.getSelectedId() - 1); };
    content.addAndMakeVisible (preset);

    const char* ids[] = { "midair", "midfreq", "highair", "highfreq", "sensitivity", "smooth", "harmonics", "mix", "output" };
    const char* names[] = { "MID AIR", "FREQ", "HIGH AIR", "FREQ", "SENSITIVITY", "SMOOTH", "HARMONICS", "MIX", "OUTPUT" };
    const char* tips[] = { "Band boost: exactly this gain at its frequency, parallel band-pass (Q 0.7).", "Centre of the mid air band.",
                           "Shelf boost: first-order high shelf, tends to this gain above its frequency.", "Corner of the high shelf.",
                           "High band RMS (above 4 kHz) where the boost starts to back off.",
                           "How much of the boost is removed on loud, bright passages (reached 12 dB above the sensitivity).",
                           "Adds harmonics generated from the content above 3 kHz (asymmetric curve: even and odd).",
                           "Parallel blend with the dry signal.", "Output gain." };
    for (size_t k = 0; k < knobs.size(); ++k)
    {
        auto& kn = knobs[k];
        kn.name = names[k];
        kn.s.setTextBoxStyle (Slider::TextBoxBelow, false, 74, 18);
        kn.s.setTooltip (tips[k]);
        kn.att = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.state, ids[k], kn.s);
        content.addAndMakeVisible (kn.s);
    }
    content.sendLookAndFeelChange();   // value boxes are created before the skin is known
    setResizable (true, true);
    setResizeLimits (fullW * 6 / 10, fullH * 6 / 10, fullW * 2, fullH * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) fullW / fullH);
    setSize (fullW, fullH);
    startTimerHz (30);
}

AirExciterEditor::~AirExciterEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void AirExciterEditor::resized()
{
    content.setBounds (0, 0, fullW, fullH);
    assist.setBounds ({});   // not part of the arrangement
    content.setTransform (AffineTransform::scale ((float) getWidth() / fullW, (float) getHeight() / fullH));
    auto header = Rectangle<int> (0, 0, designW, 56).reduced (16, 14);
    preset.setBounds (header.removeFromRight (200));

    auto body = Rectangle<int> (0, 56, designW, designH - 56).reduced (16, 12);
    auto controls = body.removeFromBottom (200);
    body.removeFromBottom (12);
    meterBox = body.removeFromRight (190); body.removeFromRight (12);
    dispBox = body;
    display.setBounds (dispBox.reduced (10).withTrimmedTop (18));
    meter.setBounds (meterBox.reduced (10).withTrimmedTop (18));

    toneBox = controls.removeFromLeft (400); controls.removeFromLeft (12);
    outBox = controls.removeFromRight (300); controls.removeFromRight (12);
    adaptBox = controls;
    auto row = [this] (Rectangle<int> box, std::initializer_list<int> ks)
    {
        auto r = box.reduced (10).withTrimmedTop (22);
        const int w = r.getWidth() / (int) ks.size();
        for (int k : ks) { auto c = r.removeFromLeft (w).reduced (3, 2); c.removeFromTop (16); knobs[(size_t) k].s.setBounds (c); }
    };
    row (toneBox, { 0, 1, 2, 3 });
    row (adaptBox, { 4, 5 });
    row (outBox, { 6, 7, 8 });
    visual.place (content, Rectangle<int> (0, 56, designW, designH - 56).reduced (16, 12), { &dispBox, &meterBox, &toneBox, &adaptBox, &outBox });
    assist.place (16, fullH - assist.height, fullW - 32);
}

void AirExciterEditor::timerCallback()
{
    auto fall = [] (float c, float v) { return v >= c ? v : jmax (v, c - 1.5f); };
    inPk = fall (inPk, proc.engine.inputPeakDb.load());
    outPk = fall (outPk, proc.engine.outputPeakDb.load());
    display.repaint(); meter.repaint();
    repaint (0, 0, fullW, 56);
}

void AirExciterEditor::paint (Graphics& g)
{
    using namespace xazaui;
    g.addTransform (content.getTransform());
    lnf.paintFace (g, content, fullW, fullH, 300);
    g.setColour (faceInk); g.setFont (xazaui::uiFont (11.0f));
    g.drawText ("dynamic high-frequency air  |  latency 0", 300, 12, 300, 14, Justification::centredLeft);
    auto pk = [] (float v) { return v <= -119.0f ? String ("-inf") : String (v, 1); };
    g.drawText ("IN " + pk (inPk) + "   OUT " + pk (outPk) + " dBFS", 300, 28, 300, 14, Justification::centredLeft);

    auto box = [&] (Rectangle<int> a, const char* title)
    {
        panelBox (g, a, title);
    };
    box (dispBox, "AIR CURVE");
    box (meterBox, "DYNAMICS");
    box (toneBox, "AIR");
    box (adaptBox, "DYNAMIC");
    box (outBox, "HARMONICS / OUTPUT");
    for (size_t k = 0; k < knobs.size(); ++k)
    {
        const bool main = k == 0 || k == 2 || k == 4 || k == 5 || k == 6;
        g.setColour (main ? text : dim); g.setFont (xazaui::uiFont (main ? 12.5f : 11.0f, Font::bold));
        g.drawText (knobs[k].name, knobs[k].s.getBounds().withHeight (16).translated (0, -16).expanded (8, 0), Justification::centred);
    }
}
