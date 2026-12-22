#include "PluginEditor.h"

using namespace juce;


void GainHistory::refresh()
{
    const int w = engine.history.write.load (std::memory_order_acquire);
    constexpr int count = 2000;   // 1 point per ms
    gain.resize (count); level.resize (count);
    for (int i = 0; i < count; ++i)
    {
        const int idx = (w - count + i + xaza::transient::History::size) & (xaza::transient::History::size - 1);
        gain[(size_t) i] = engine.history.gainDb[(size_t) idx].load (std::memory_order_relaxed);
        level[(size_t) i] = engine.history.levelDb[(size_t) idx].load (std::memory_order_relaxed);
    }
    repaint();
}

void GainHistory::paint (Graphics& g)
{
    using namespace xazaui;
    XAZA_SCREEN;
    auto r = getLocalBounds().toFloat();
    xazaui::screenFill (g, r);
    const float mid = r.getCentreY(), half = r.getHeight() * 0.5f - 6.0f;
    g.setColour (panelEdge);
    for (float db : { -rangeDb, -rangeDb * 0.5f, 0.0f, rangeDb * 0.5f, rangeDb })
    {
        const float y = mid - db / rangeDb * half;
        g.drawHorizontalLine ((int) y, r.getX(), r.getRight());
        g.setColour (dim); g.setFont (xazaui::uiFont (9.0f));
        g.drawText ((db > 0 ? "+" : "") + String (db, 0), (int) r.getX() + 2, (int) y - 10, 30, 10, Justification::centredLeft);
        g.setColour (panelEdge);
    }
    if (gain.empty()) return;
    const float dx = r.getWidth() / (float) gain.size();
    // level (grey), -60..0 dBFS mapped to the full height
    Path lv;
    for (size_t i = 0; i < level.size(); ++i)
    {
        const float y = jmap (jlimit (-60.0f, 0.0f, level[i]), -60.0f, 0.0f, r.getBottom() - 2.0f, r.getY() + 2.0f);
        if (i == 0) lv.startNewSubPath (r.getX(), y); else lv.lineTo (r.getX() + dx * (float) i, y);
    }
    g.setColour (dim.withAlpha (0.5f)); g.strokePath (lv, PathStrokeType (1.0f));
    for (size_t i = 0; i < gain.size(); ++i)
    {
        const float v = jlimit (-rangeDb, rangeDb, gain[i]);
        const float y = mid - v / rangeDb * half;
        g.setColour (v >= 0.0f ? green.withAlpha (0.8f) : warn.withAlpha (0.8f));
        g.fillRect (r.getX() + dx * (float) i, std::min (y, mid), std::max (1.0f, dx), std::abs (y - mid) + 0.5f);
    }
}

TransientShaperEditor::TransientShaperEditor (TransientShaperProcessor& p) : AudioProcessorEditor (p), proc (p), history (p.engine)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);
    content.addAndMakeVisible (visual);
    content.addAndMakeVisible (assist);
    content.addAndMakeVisible (history);
    history.setTooltip ("Last 2 seconds: detector level (line) and the gain applied (above the centre = boost, below = cut).");

    preset.setTextWhenNothingSelected ("Presets");
    int id = 1; for (const auto& f : TransientShaperProcessor::factoryPresets()) preset.addItem (f.name, id++);
    preset.onChange = [this] { proc.applyFactoryPreset (preset.getSelectedId() - 1); };
    content.addAndMakeVisible (preset);

    const char* ids[] = { "attack", "sustain", "atktime", "sustime", "range", "focus", "link", "mix", "output" };
    const char* names[] = { "ATTACK", "SUSTAIN", "ATTACK TIME", "SUSTAIN TIME", "RANGE", "FOCUS HPF", "LINK", "MIX", "OUTPUT" };
    const char* tips[] = { "Raise (+) or soften (-) the start of each note or hit. Independent of the input level.",
                           "Raise (+) or reduce (-) the tail / room after each hit. Independent of the input level.",
                           "How long an onset counts as attack (longer = more of the hit is shaped).",
                           "How long a tail counts as sustain (longer = longer tails are shaped).",
                           "Maximum boost or cut.",
                           "High-pass on the detector only: ignores low-frequency energy (e.g. a kick under a snare). Off below 20 Hz.",
                           "Stereo link: 100 % = both channels get the same gain.",
                           "Parallel blend with the dry signal (sample-aligned, latency 0).",
                           "Output gain." };
    for (size_t k = 0; k < knobs.size(); ++k)
    {
        auto& kn = knobs[k];
        kn.name = names[k];
        kn.s.setTextBoxStyle (Slider::TextBoxBelow, false, k < 2 ? 80 : 66, 18);
        kn.s.setTooltip (tips[k]);
        kn.att = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.state, ids[k], kn.s);
        content.addAndMakeVisible (kn.s);
    }
    knobs[0].s.setDoubleClickReturnValue (true, 0.0); knobs[1].s.setDoubleClickReturnValue (true, 0.0);
    deltaAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.state, "delta", delta);
    delta.setTooltip ("Listen only to what the shaper adds or removes.");
    content.addAndMakeVisible (delta);

    content.sendLookAndFeelChange();   // value boxes are created before the skin is known
    setResizable (true, true);
    setResizeLimits (fullW * 6 / 10, fullH * 6 / 10, fullW * 2, fullH * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) fullW / fullH);
    setSize (fullW, fullH);
    startTimerHz (30);
}

TransientShaperEditor::~TransientShaperEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void TransientShaperEditor::resized()
{
    content.setBounds (0, 0, fullW, fullH);
    assist.setBounds ({});   // not part of the arrangement
    content.setTransform (AffineTransform::scale ((float) getWidth() / fullW, (float) getHeight() / fullH));
    auto header = Rectangle<int> (0, 0, designW, 56).reduced (16, 14);
    preset.setBounds (header.removeFromRight (200));
    header.removeFromRight (12);
    delta.setBounds (header.removeFromRight (70));

    auto body = Rectangle<int> (0, 56, designW, designH - 56).reduced (16, 12);
    histBox = body.removeFromBottom (170);
    body.removeFromBottom (12);
    mainBox = body.removeFromLeft (360);
    body.removeFromLeft (12);
    outBox = body.removeFromRight (220);
    body.removeFromRight (12);
    timeBox = body;
    history.setBounds (histBox.reduced (10).withTrimmedTop (16));

    auto place = [this] (int k, Rectangle<int> r) { r.removeFromTop (16); knobs[(size_t) k].s.setBounds (r); };
    auto mb = mainBox.reduced (12).withTrimmedTop (16);
    place (0, mb.removeFromLeft (mb.getWidth() / 2).reduced (6));
    place (1, mb.reduced (6));
    auto tb = timeBox.reduced (10).withTrimmedTop (16);
    const int th = tb.getHeight() / 2;
    place (2, Rectangle<int> (tb.getX(), tb.getY(), tb.getWidth() / 2, th).reduced (4));
    place (3, Rectangle<int> (tb.getCentreX(), tb.getY(), tb.getWidth() / 2, th).reduced (4));
    place (4, Rectangle<int> (tb.getX(), tb.getY() + th, tb.getWidth() / 2, th).reduced (4));
    place (5, Rectangle<int> (tb.getCentreX(), tb.getY() + th, tb.getWidth() / 2, th).reduced (4));
    auto ob = outBox.reduced (10).withTrimmedTop (16);
    const int oh = ob.getHeight() / 2;
    place (6, Rectangle<int> (ob.getX(), ob.getY(), ob.getWidth() / 2, oh).reduced (4));
    place (7, Rectangle<int> (ob.getCentreX(), ob.getY(), ob.getWidth() / 2, oh).reduced (4));
    place (8, Rectangle<int> (ob.getX() + ob.getWidth() / 4, ob.getY() + oh, ob.getWidth() / 2, oh).reduced (4));
    visual.place (content, Rectangle<int> (0, 56, designW, designH - 56).reduced (16, 12), { &mainBox, &timeBox, &outBox, &histBox });
    assist.place (16, fullH - assist.height, fullW - 32);
}

void TransientShaperEditor::timerCallback()
{
    auto fall = [] (float c, float v) { return v >= c ? v : jmax (v, c - 1.5f); };
    inPk = fall (inPk, proc.engine.meters.inputPeakDb.load());
    outPk = fall (outPk, proc.engine.meters.outputPeakDb.load());
    history.rangeDb = proc.state.getRawParameterValue ("range")->load();
    history.refresh();
    repaint();
}

void TransientShaperEditor::paint (Graphics& g)
{
    using namespace xazaui;
    g.addTransform (content.getTransform());
    lnf.paintFace (g, content, fullW, fullH, 300);
    g.setColour (faceInk); g.setFont (xazaui::uiFont (11.0f));
    g.drawText ("level-independent  |  0 latency", 300, 12, 220, 14, Justification::centredLeft);
    auto pk = [] (float v) { return v <= -119.0f ? String ("-inf") : String (v, 1); };
    g.drawText ("IN " + pk (inPk) + "   OUT " + pk (outPk) + " dBFS", 300, 28, 220, 14, Justification::centredLeft);

    auto box = [&] (Rectangle<int> a, const char* title)
    {
        panelBox (g, a, title);
    };
    box (mainBox, "SHAPE");
    box (timeBox, "DETECTOR");
    box (outBox, "OUTPUT");
    box (histBox, "GAIN (last 2 s)");
    for (size_t k = 0; k < knobs.size(); ++k)
    {
        g.setColour (k < 2 ? text : dim); g.setFont (xazaui::uiFont (k < 2 ? 13.0f : 11.0f, Font::bold));
        g.drawText (knobs[k].name, knobs[k].s.getBounds().withHeight (16).translated (0, -16), Justification::centred);
    }
}
