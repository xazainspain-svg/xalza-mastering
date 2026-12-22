#include "PluginEditor.h"

using namespace juce;


void ReductionHistory::refresh()
{
    const int w = engine.history.write.load (std::memory_order_acquire);
    constexpr int count = 2000;   // 1 point per ms
    gain.resize (count); level.resize (count);
    for (int i = 0; i < count; ++i)
    {
        const int idx = (w - count + i + xaza::deess::History::size) & (xaza::deess::History::size - 1);
        gain[(size_t) i] = engine.history.gainDb[(size_t) idx].load (std::memory_order_relaxed);
        level[(size_t) i] = engine.history.bandDb[(size_t) idx].load (std::memory_order_relaxed);
    }
    repaint();
}

void ReductionHistory::paint (Graphics& g)
{
    using namespace xazaui;
    XAZA_SCREEN;
    auto r = getLocalBounds().toFloat();
    xazaui::screenFill (g, r);
    // level scale: relative -40..0 dB or absolute -80..0 dBFS over the full height; reduction 0..-24 dB from the top
    const float lo = relative ? -40.0f : -80.0f;
    auto yl = [&] (float db) { return jmap (jlimit (lo, 0.0f, db), lo, 0.0f, r.getBottom() - 2.0f, r.getY() + 2.0f); };
    g.setColour (panelEdge);
    for (float f : { 0.25f, 0.5f, 0.75f }) g.drawHorizontalLine ((int) (r.getY() + f * r.getHeight()), r.getX(), r.getRight());
    if (gain.empty()) return;
    const float dx = r.getWidth() / (float) gain.size();
    Path lv;
    for (size_t i = 0; i < level.size(); ++i)
    {
        const float y = yl (level[i]);
        if (i == 0) lv.startNewSubPath (r.getX(), y); else lv.lineTo (r.getX() + dx * (float) i, y);
    }
    g.setColour (dim.withAlpha (0.7f)); g.strokePath (lv, PathStrokeType (1.0f));
    g.setColour (green.withAlpha (0.7f));
    const float ty = yl (thresholdDb);
    g.drawHorizontalLine ((int) ty, r.getX(), r.getRight());
    g.setFont (xazaui::uiFont (9.0f));
    g.drawText ("threshold", (int) r.getRight() - 60, (int) ty - 11, 56, 10, Justification::centredRight);
    for (size_t i = 0; i < gain.size(); ++i)
    {
        const float v = jlimit (0.0f, 24.0f, -gain[i]);
        if (v <= 0.0f) continue;
        g.setColour (warn.withAlpha (0.75f));
        g.fillRect (r.getX() + dx * (float) i, r.getY(), std::max (1.0f, dx), v / 24.0f * r.getHeight() * 0.6f);
    }
    g.setColour (dim); xazaui::keyText (g, "*reduction 0..-24 dB, from the top*  |  detector " + String (relative ? "relative to full band" : "dBFS"), { r.getX() + 4, r.getBottom() - 13, 400, 12 }, Justification::centredLeft, { warn });
}

DeEsserEditor::DeEsserEditor (DeEsserProcessor& p) : AudioProcessorEditor (p), proc (p), history (p.engine)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);
    content.addAndMakeVisible (visual);
    content.addAndMakeVisible (assist);
    content.addAndMakeVisible (history);
    history.setTooltip ("Last 2 seconds: detector level (line), threshold (horizontal line) and the reduction applied (from the top).");

    preset.setTextWhenNothingSelected ("Presets");
    int id = 1; for (const auto& f : DeEsserProcessor::factoryPresets()) preset.addItem (f.name, id++);
    preset.onChange = [this] { proc.applyFactoryPreset (preset.getSelectedId() - 1); };
    content.addAndMakeVisible (preset);
    mode.addItemList ({ "Split", "Wide", "Shelf" }, 1);
    modeAtt = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (proc.state, "mode", mode);
    mode.setTooltip ("Split: cut only the sibilance band. Wide: turn the whole signal down while it is sibilant. Shelf: gentle high shelf above about half the frequency.");
    content.addAndMakeVisible (mode);
    detect.addItemList ({ "Absolute", "Relative" }, 1);
    detectAtt = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (proc.state, "detect", detect);
    detect.setTooltip ("Relative: the band is compared with the whole signal (same result at any input level; threshold -30..0 dB). Absolute: band level in dBFS.");
    content.addAndMakeVisible (detect);

    const char* ids[] = { "freq", "width", "threshold", "ratio", "range", "release", "output" };
    const char* names[] = { "FREQUENCY", "WIDTH", "THRESHOLD", "RATIO", "RANGE", "RELEASE", "OUTPUT" };
    const char* tips[] = { "Centre of the sibilance band (Split) or start of the high band (Wide / Shelf detector).",
                           "Bandwidth of the Split band and detector (Q: higher = narrower).",
                           "Relative: how close to the full-band level the sibilance band may get. Absolute: band level in dBFS.",
                           "How strongly the band is pulled down above the threshold.",
                           "Maximum reduction.",
                           "How fast the reduction lets go.",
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
    laAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.state, "lookahead", lookahead);
    lookahead.setTooltip ("2 ms lookahead: catches the start of each 's' (adds 2 ms latency, reported to the host).");
    listenAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.state, "listen", listen);
    listen.setTooltip ("Hear the detector band.");
    deltaAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.state, "delta", delta);
    delta.setTooltip ("Hear only what is removed.");
    for (auto* b : { &lookahead, &listen, &delta }) content.addAndMakeVisible (b);

    content.sendLookAndFeelChange();   // value boxes are created before the skin is known
    setResizable (true, true);
    setResizeLimits (fullW * 6 / 10, fullH * 6 / 10, fullW * 2, fullH * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) fullW / fullH);
    setSize (fullW, fullH);
    startTimerHz (30);
}

DeEsserEditor::~DeEsserEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void DeEsserEditor::resized()
{
    content.setBounds (0, 0, fullW, fullH);
    assist.setBounds ({});   // not part of the arrangement
    content.setTransform (AffineTransform::scale ((float) getWidth() / fullW, (float) getHeight() / fullH));
    auto header = Rectangle<int> (0, 0, designW, 56).reduced (16, 14);
    preset.setBounds (header.removeFromRight (190));
    header.removeFromRight (10);
    delta.setBounds (header.removeFromRight (64)); header.removeFromRight (6);
    listen.setBounds (header.removeFromRight (68)); header.removeFromRight (6);
    lookahead.setBounds (header.removeFromRight (96));

    auto body = Rectangle<int> (0, 56, designW, designH - 56).reduced (16, 12);
    histBox = body.removeFromBottom (190);
    body.removeFromBottom (12);
    detBox = body.removeFromLeft (390); body.removeFromLeft (12);
    outBox = body.removeFromRight (150); body.removeFromRight (12);
    dynBox = body;
    history.setBounds (histBox.reduced (10).withTrimmedTop (16));

    auto place = [this] (int k, Rectangle<int> r) { r.removeFromTop (16); knobs[(size_t) k].s.setBounds (r); };
    auto db = detBox.reduced (10).withTrimmedTop (18);
    auto combos = db.removeFromTop (26);
    mode.setBounds (combos.removeFromLeft (combos.getWidth() / 2).reduced (4, 0));
    detect.setBounds (combos.reduced (4, 0));
    db.removeFromTop (6);
    const int cw = db.getWidth() / 3;
    for (int k = 0; k < 3; ++k) place (k, db.removeFromLeft (cw).reduced (3, 2));
    auto yb = dynBox.reduced (10).withTrimmedTop (18).withTrimmedTop (32);
    const int dw = yb.getWidth() / 3;
    for (int k = 3; k < 6; ++k) place (k, yb.removeFromLeft (dw).reduced (3, 2));
    place (6, outBox.reduced (10).withTrimmedTop (50).reduced (3, 2));
    visual.place (content, Rectangle<int> (0, 56, designW, designH - 56).reduced (16, 12), { &detBox, &dynBox, &outBox, &histBox });
    assist.place (16, fullH - assist.height, fullW - 32);
}

void DeEsserEditor::timerCallback()
{
    auto fall = [] (float c, float v) { return v >= c ? v : jmax (v, c - 1.5f); };
    inPk = fall (inPk, proc.engine.inputPeakDb.load());
    outPk = fall (outPk, proc.engine.outputPeakDb.load());
    const float m = proc.engine.maxReductionDb.load();
    red = m <= red ? m : jmin (0.0f, red + 0.5f);
    history.relative = proc.state.getRawParameterValue ("detect")->load() > 0.5f;
    history.thresholdDb = proc.state.getRawParameterValue ("threshold")->load();
    if (history.relative) history.thresholdDb = jmax (-30.0f, history.thresholdDb);
    history.refresh();
    repaint();
}

void DeEsserEditor::paint (Graphics& g)
{
    using namespace xazaui;
    g.addTransform (content.getTransform());
    lnf.paintFace (g, content, fullW, fullH, 260);
    g.setColour (faceInk); g.setFont (xazaui::uiFont (11.0f));
    g.drawText ("latency " + String (proc.getLatencySamples()) + " smp   |   GR " + String (red, 1) + " dB", 260, 12, 240, 14, Justification::centredLeft);
    auto pk = [] (float v) { return v <= -119.0f ? String ("-inf") : String (v, 1); };
    g.drawText ("IN " + pk (inPk) + "   OUT " + pk (outPk) + " dBFS", 260, 28, 240, 14, Justification::centredLeft);

    auto box = [&] (Rectangle<int> a, const char* title)
    {
        panelBox (g, a, title);
    };
    box (detBox, "DETECTION");
    box (dynBox, "REDUCTION");
    box (outBox, "OUTPUT");
    box (histBox, "ACTIVITY (last 2 s)");
    for (size_t k = 0; k < knobs.size(); ++k)
    {
        g.setColour (k == 0 || k == 2 ? text : dim); g.setFont (xazaui::uiFont (k == 0 || k == 2 ? 13.0f : 11.0f, Font::bold));
        g.drawText (knobs[k].name, knobs[k].s.getBounds().withHeight (16).translated (0, -16), Justification::centred);
    }
}
