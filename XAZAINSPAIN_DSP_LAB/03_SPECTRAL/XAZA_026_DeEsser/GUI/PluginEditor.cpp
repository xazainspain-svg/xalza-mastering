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
    auto r = getLocalBounds().toFloat();
    g.setColour (background); g.fillRect (r);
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
    g.setFont (FontOptions (9.0f));
    g.drawText ("threshold", (int) r.getRight() - 60, (int) ty - 11, 56, 10, Justification::centredRight);
    for (size_t i = 0; i < gain.size(); ++i)
    {
        const float v = jlimit (0.0f, 24.0f, -gain[i]);
        if (v <= 0.0f) continue;
        g.setColour (warn.withAlpha (0.75f));
        g.fillRect (r.getX() + dx * (float) i, r.getY(), std::max (1.0f, dx), v / 24.0f * r.getHeight() * 0.6f);
    }
    g.setColour (dim); g.drawText ("reduction 0..-24 dB (amber, from the top)  |  detector " + String (relative ? "relative to full band" : "dBFS"), (int) r.getX() + 4, (int) r.getBottom() - 12, 400, 10, Justification::centredLeft);
}

DeEsserEditor::DeEsserEditor (DeEsserProcessor& p) : AudioProcessorEditor (p), proc (p), history (p.engine)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);
    content.addAndMakeVisible (history);
    history.setTooltip ("Last 2 seconds: detector level (grey), threshold (green) and the reduction applied (amber).");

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

    setResizable (true, true);
    setResizeLimits (designW * 6 / 10, designH * 6 / 10, designW * 2, designH * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) designW / designH);
    setSize (designW, designH);
    startTimerHz (30);
}

DeEsserEditor::~DeEsserEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void DeEsserEditor::resized()
{
    content.setBounds (0, 0, designW, designH);
    content.setTransform (AffineTransform::scale ((float) getWidth() / designW, (float) getHeight() / designH));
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
    g.fillAll (background);
    g.addTransform (content.getTransform());
    g.setColour (text); g.setFont (FontOptions (19.0f, Font::bold));
    g.drawText ("XAZA DE-ESSER", 16, 8, 320, 24, Justification::centredLeft);
    g.setColour (green); g.setFont (FontOptions (10.0f));
    g.drawText ("XAZAINSPAIN AUDIO TECHNOLOGIES", 16, 30, 300, 14, Justification::centredLeft);
    g.setColour (dim); g.setFont (FontOptions (11.0f));
    g.drawText ("latency " + String (proc.getLatencySamples()) + " smp   |   GR " + String (red, 1) + " dB", 260, 12, 240, 14, Justification::centredLeft);
    auto pk = [] (float v) { return v <= -119.0f ? String ("-inf") : String (v, 1); };
    g.drawText ("IN " + pk (inPk) + "   OUT " + pk (outPk) + " dBFS", 260, 28, 240, 14, Justification::centredLeft);
    g.setColour (panelEdge); g.drawHorizontalLine (56, 0.0f, (float) designW);

    auto box = [&] (Rectangle<int> a, const char* title)
    {
        g.setColour (panel); g.fillRoundedRectangle (a.toFloat(), 4.0f);
        g.setColour (panelEdge); g.drawRoundedRectangle (a.toFloat(), 4.0f, 1.0f);
        g.setColour (dim); g.setFont (FontOptions (12.0f, Font::bold));
        g.drawText (title, a.reduced (12, 6).removeFromTop (16), Justification::centredLeft);
    };
    box (detBox, "DETECTION");
    box (dynBox, "REDUCTION");
    box (outBox, "OUTPUT");
    box (histBox, "ACTIVITY (last 2 s)");
    for (size_t k = 0; k < knobs.size(); ++k)
    {
        g.setColour (k == 0 || k == 2 ? text : dim.brighter (0.4f)); g.setFont (FontOptions (k == 0 || k == 2 ? 13.0f : 11.0f, Font::bold));
        g.drawText (knobs[k].name, knobs[k].s.getBounds().withHeight (16).translated (0, -16), Justification::centred);
    }
}
