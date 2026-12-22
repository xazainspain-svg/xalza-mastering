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
    auto r = getLocalBounds().toFloat().reduced (0, 4);
    g.setColour (background); g.fillRect (getLocalBounds());
    if (bands < 2) return;
    const float range = 18.0f;   // +-18 dB
    auto y = [&] (float db) { return r.getCentreY() - jlimit (-range, range, db) / range * (r.getHeight() * 0.5f); };
    auto xc = [&] (int b) { return r.getX() + (b + 0.5f) * r.getWidth() / (float) bands; };
    g.setFont (FontOptions (9.0f));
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
    g.setColour (dim); g.setFont (FontOptions (10.0f));
    g.drawText (open ? "analysing" : "gate closed / waiting for signal", getLocalBounds().reduced (6, 2).removeFromTop (14), Justification::centredLeft);
}

TonalBalanceEditor::TonalBalanceEditor (TonalBalanceProcessor& p) : AudioProcessorEditor (p), proc (p), display (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);
    content.addAndMakeVisible (display);
    display.setTooltip ("Grey bars: how far each 1/3 octave of the long-term spectrum is from the target. Green: target tilt. Amber: correction applied now (dB).");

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

    setResizable (true, true);
    setResizeLimits (designW * 6 / 10, designH * 6 / 10, designW * 2, designH * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) designW / designH);
    setSize (designW, designH);
    startTimerHz (30);
}

TonalBalanceEditor::~TonalBalanceEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void TonalBalanceEditor::resized()
{
    content.setBounds (0, 0, designW, designH);
    content.setTransform (AffineTransform::scale ((float) getWidth() / designW, (float) getHeight() / designH));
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
    g.fillAll (background);
    g.addTransform (content.getTransform());
    g.setColour (text); g.setFont (FontOptions (19.0f, Font::bold));
    g.drawText ("XAZA TONAL BALANCE", 16, 8, 340, 24, Justification::centredLeft);
    g.setColour (green); g.setFont (FontOptions (10.0f));
    g.drawText ("XAZAINSPAIN AUDIO TECHNOLOGIES", 16, 30, 300, 14, Justification::centredLeft);
    g.setColour (dim); g.setFont (FontOptions (11.0f));
    const double ms = 1000.0 * proc.getLatencySamples() / jmax (1.0, proc.getSampleRate());
    g.drawText ("adaptive tonal balance  |  latency " + String (proc.getLatencySamples()) + " smp (" + String (ms, 1) + " ms)", 300, 12, 320, 14, Justification::centredLeft);
    auto pk = [] (float v) { return v <= -119.0f ? String ("-inf") : String (v, 1); };
    g.drawText ("IN " + pk (inPk) + "  OUT " + pk (outPk) + " dBFS", 300, 28, 300, 14, Justification::centredLeft);
    g.setColour (panelEdge); g.drawHorizontalLine (56, 0.0f, (float) designW);

    auto box = [&] (Rectangle<int> a, const char* title)
    {
        g.setColour (panel); g.fillRoundedRectangle (a.toFloat(), 4.0f);
        g.setColour (panelEdge); g.drawRoundedRectangle (a.toFloat(), 4.0f, 1.0f);
        g.setColour (dim); g.setFont (FontOptions (12.0f, Font::bold));
        g.drawText (title, a.reduced (12, 6).removeFromTop (16), Justification::centredLeft);
    };
    box (dispBox, "BALANCE vs TARGET (1/3 octave)");
    box (mainBox, "CORRECTION");
    box (timeBox, "ANALYSIS");
    box (rangeBox, "FREQUENCY RANGE");
    box (outBox, "OUTPUT");
    for (size_t k = 0; k < knobs.size(); ++k)
    {
        g.setColour (k < 2 ? text : dim.brighter (0.4f)); g.setFont (FontOptions (k < 2 ? 13.0f : 11.0f, Font::bold));
        g.drawText (knobs[k].name, knobs[k].s.getBounds().withHeight (16).translated (0, -16), Justification::centred);
    }
}
