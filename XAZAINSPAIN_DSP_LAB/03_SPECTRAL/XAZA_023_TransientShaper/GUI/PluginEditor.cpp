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
    auto r = getLocalBounds().toFloat();
    g.setColour (background); g.fillRect (r);
    const float mid = r.getCentreY(), half = r.getHeight() * 0.5f - 6.0f;
    g.setColour (panelEdge);
    for (float db : { -rangeDb, -rangeDb * 0.5f, 0.0f, rangeDb * 0.5f, rangeDb })
    {
        const float y = mid - db / rangeDb * half;
        g.drawHorizontalLine ((int) y, r.getX(), r.getRight());
        g.setColour (dim); g.setFont (FontOptions (9.0f));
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
    content.addAndMakeVisible (history);
    history.setTooltip ("Last 2 seconds: detector level (grey) and the gain applied (green = boost, amber = cut).");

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

    setResizable (true, true);
    setResizeLimits (designW * 6 / 10, designH * 6 / 10, designW * 2, designH * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) designW / designH);
    setSize (designW, designH);
    startTimerHz (30);
}

TransientShaperEditor::~TransientShaperEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void TransientShaperEditor::resized()
{
    content.setBounds (0, 0, designW, designH);
    content.setTransform (AffineTransform::scale ((float) getWidth() / designW, (float) getHeight() / designH));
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
    g.fillAll (background);
    g.addTransform (content.getTransform());
    g.setColour (text); g.setFont (FontOptions (19.0f, Font::bold));
    g.drawText ("XAZA TRANSIENT SHAPER", 16, 8, 320, 24, Justification::centredLeft);
    g.setColour (green); g.setFont (FontOptions (10.0f));
    g.drawText ("XAZAINSPAIN AUDIO TECHNOLOGIES", 16, 30, 300, 14, Justification::centredLeft);
    g.setColour (dim); g.setFont (FontOptions (11.0f));
    g.drawText ("level-independent  |  0 latency", 300, 12, 220, 14, Justification::centredLeft);
    auto pk = [] (float v) { return v <= -119.0f ? String ("-inf") : String (v, 1); };
    g.drawText ("IN " + pk (inPk) + "   OUT " + pk (outPk) + " dBFS", 300, 28, 220, 14, Justification::centredLeft);
    g.setColour (panelEdge); g.drawHorizontalLine (56, 0.0f, (float) designW);

    auto box = [&] (Rectangle<int> a, const char* title)
    {
        g.setColour (panel); g.fillRoundedRectangle (a.toFloat(), 4.0f);
        g.setColour (panelEdge); g.drawRoundedRectangle (a.toFloat(), 4.0f, 1.0f);
        g.setColour (dim); g.setFont (FontOptions (12.0f, Font::bold));
        g.drawText (title, a.reduced (12, 6).removeFromTop (16), Justification::centredLeft);
    };
    box (mainBox, "SHAPE");
    box (timeBox, "DETECTOR");
    box (outBox, "OUTPUT");
    box (histBox, "GAIN (last 2 s)");
    for (size_t k = 0; k < knobs.size(); ++k)
    {
        g.setColour (k < 2 ? text : dim.brighter (0.4f)); g.setFont (FontOptions (k < 2 ? 13.0f : 11.0f, Font::bold));
        g.drawText (knobs[k].name, knobs[k].s.getBounds().withHeight (16).translated (0, -16), Justification::centred);
    }
}
