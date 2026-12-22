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

float ReductionDisplay::xFor (double f, float w) const
{
    return (float) (std::log (f / 20.0) / std::log (1000.0)) * w;
}

void ReductionDisplay::refresh()
{
    for (int i = 0; i < xaza::reso::curvePoints; ++i)
    {
        spec[(size_t) i] = proc.engine.spectrumDb[(size_t) i].load (std::memory_order_relaxed);
        const float r = proc.engine.reductionDb[(size_t) i].load (std::memory_order_relaxed);
        red[(size_t) i] = r;
        held[(size_t) i] = r <= held[(size_t) i] ? r : held[(size_t) i] + 0.25f;   // slow-return peak hold (display only)
    }
    repaint();
}

void ReductionDisplay::paint (Graphics& g)
{
    using namespace xazaui;
    auto r = getLocalBounds().toFloat();
    g.setColour (background); g.fillRect (r);
    const float w = r.getWidth(), h = r.getHeight();
    g.setFont (FontOptions (9.0f));
    for (double f : { 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0 })
    {
        const float x = r.getX() + xFor (f, w);
        g.setColour (panelEdge); g.drawVerticalLine ((int) x, r.getY(), r.getBottom());
        g.setColour (dim); g.drawText (f >= 1000.0 ? String (f / 1000.0, 0) + "k" : String (f, 0), (int) x + 2, (int) r.getBottom() - 12, 30, 10, Justification::centredLeft);
    }
    // reduction scale 0..-24 dB occupies the top half
    const float redH = h * 0.5f;
    for (float db : { -6.0f, -12.0f, -18.0f, -24.0f })
    {
        const float y = r.getY() + -db / 24.0f * redH;
        g.setColour (panelEdge.withAlpha (0.6f)); g.drawHorizontalLine ((int) y, r.getX(), r.getRight());
        g.setColour (dim); g.drawText (String (db, 0), (int) r.getRight() - 28, (int) y - 10, 26, 10, Justification::centredRight);
    }
    const int n = xaza::reso::curvePoints;
    auto px = [&] (int i) { return r.getX() + xFor (xaza::reso::curveFreq (i), w); };
    // spectrum: -96..0 dBFS over the full height
    Path sp; sp.startNewSubPath (r.getX(), r.getBottom());
    for (int i = 0; i < n; ++i) sp.lineTo (px (i), jmap (jlimit (-96.0f, 0.0f, spec[(size_t) i]), -96.0f, 0.0f, r.getBottom(), r.getY()));
    sp.lineTo (r.getRight(), r.getBottom()); sp.closeSubPath();
    g.setColour (dim.withAlpha (0.18f)); g.fillPath (sp);
    g.setColour (dim.withAlpha (0.55f)); g.strokePath (sp, PathStrokeType (1.0f));
    // largest cut allowed at each frequency: Depth x region weight (Low / High / Tilt)
    xaza::reso::Params p; const float depth = proc.state.getRawParameterValue ("depth")->load(); p.lowHz = proc.state.getRawParameterValue ("low")->load(); p.highHz = proc.state.getRawParameterValue ("high")->load();
    p.tiltDbOct = proc.state.getRawParameterValue ("tilt")->load();
    Path wp;
    for (int i = 0; i < n; ++i)
    {
        const float lim = jmin (24.0f, depth * (float) std::min (1.0, xaza::reso::regionWeight (p, xaza::reso::curveFreq (i))));
        const float y = r.getY() + lim / 24.0f * redH;
        if (i == 0) wp.startNewSubPath (px (i), y); else wp.lineTo (px (i), y);
    }
    g.setColour (green.withAlpha (0.6f)); g.strokePath (wp, PathStrokeType (1.0f, PathStrokeType::curved));
    // live reduction (filled from the top) and peak hold
    Path rp; rp.startNewSubPath (r.getX(), r.getY());
    for (int i = 0; i < n; ++i) rp.lineTo (px (i), r.getY() + jlimit (0.0f, 24.0f, -red[(size_t) i]) / 24.0f * redH);
    rp.lineTo (r.getRight(), r.getY()); rp.closeSubPath();
    g.setColour (warn.withAlpha (0.35f)); g.fillPath (rp);
    Path hp;
    for (int i = 0; i < n; ++i)
    {
        const float y = r.getY() + jlimit (0.0f, 24.0f, -held[(size_t) i]) / 24.0f * redH;
        if (i == 0) hp.startNewSubPath (px (i), y); else hp.lineTo (px (i), y);
    }
    g.setColour (warn); g.strokePath (hp, PathStrokeType (1.5f));
}

ResonanceSuppressorEditor::ResonanceSuppressorEditor (ResonanceSuppressorProcessor& p) : AudioProcessorEditor (p), proc (p), display (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);
    content.addAndMakeVisible (display);
    display.setTooltip ("Grey: input spectrum. Amber: reduction applied right now (line = recent maximum), 0 to -24 dB from the top. Green line: the largest cut allowed at each frequency (Depth shaped by Low / High / Tilt).");

    preset.setTextWhenNothingSelected ("Presets");
    int id = 1; for (const auto& f : ResonanceSuppressorProcessor::factoryPresets()) preset.addItem (f.name, id++);
    preset.onChange = [this] { proc.applyFactoryPreset (preset.getSelectedId() - 1); };
    content.addAndMakeVisible (preset);
    detection.addItemList ({ "Stereo", "Mid/Side", "Mid only", "Side only" }, 1);
    detAtt = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (proc.state, "detection", detection);
    detection.setTooltip ("Stereo: one linked detection for L/R. Mid/Side: Mid and Side detected and cut separately. Mid only / Side only: the other part passes untouched.");
    content.addAndMakeVisible (detection);

    const char* ids[] = { "depth", "amount", "selectivity", "width", "attack", "release", "low", "high", "tilt", "mix", "output" };
    const char* names[] = { "DEPTH", "AMOUNT", "SELECTIVITY", "WIDTH", "ATTACK", "RELEASE", "LOW", "HIGH", "TILT", "MIX", "OUTPUT" };
    const char* tips[] = { "Maximum cut at any frequency.",
                           "How strongly the excess above the local spectral envelope is removed (100 % = all of it, up to Depth).",
                           "How far above its neighbourhood a peak must stand before it is touched (higher = only the sharpest resonances).",
                           "Width of the neighbourhood the peak is compared with, in octaves (wider = broader resonances are caught).",
                           "How fast a cut engages.",
                           "How fast a cut lets go.",
                           "Lowest frequency processed (4th-order edge).",
                           "Highest frequency processed (4th-order edge).",
                           "Act more on highs (+) or lows (-), dB per octave around 1 kHz.",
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
    deltaAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.state, "delta", delta);
    delta.setTooltip ("Listen only to what is being removed.");
    content.addAndMakeVisible (delta);

    setResizable (true, true);
    setResizeLimits (designW * 6 / 10, designH * 6 / 10, designW * 2, designH * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) designW / designH);
    setSize (designW, designH);
    startTimerHz (30);
}

ResonanceSuppressorEditor::~ResonanceSuppressorEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void ResonanceSuppressorEditor::resized()
{
    content.setBounds (0, 0, designW, designH);
    content.setTransform (AffineTransform::scale ((float) getWidth() / designW, (float) getHeight() / designH));
    auto header = Rectangle<int> (0, 0, designW, 56).reduced (16, 14);
    preset.setBounds (header.removeFromRight (200));
    header.removeFromRight (12);
    delta.setBounds (header.removeFromRight (70));
    header.removeFromRight (12);
    detection.setBounds (header.removeFromRight (120));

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

void ResonanceSuppressorEditor::timerCallback()
{
    auto fall = [] (float c, float v) { return v >= c ? v : jmax (v, c - 1.5f); };
    inPk = fall (inPk, proc.engine.inputPeakDb.load());
    outPk = fall (outPk, proc.engine.outputPeakDb.load());
    const float m = proc.engine.maxReductionDb.load();
    maxRed = m <= maxRed ? m : jmin (0.0f, maxRed + 0.3f);
    display.refresh();
    repaint();
}

void ResonanceSuppressorEditor::paint (Graphics& g)
{
    using namespace xazaui;
    g.fillAll (background);
    g.addTransform (content.getTransform());
    g.setColour (text); g.setFont (FontOptions (19.0f, Font::bold));
    g.drawText ("XAZA RESONANCE SUPPRESSOR", 16, 8, 340, 24, Justification::centredLeft);
    g.setColour (green); g.setFont (FontOptions (10.0f));
    g.drawText ("XAZAINSPAIN AUDIO TECHNOLOGIES", 16, 30, 300, 14, Justification::centredLeft);
    g.setColour (dim); g.setFont (FontOptions (11.0f));
    const double ms = 1000.0 * proc.getLatencySamples() / jmax (1.0, proc.getSampleRate());
    g.drawText ("dynamic spectral  |  latency " + String (proc.getLatencySamples()) + " smp (" + String (ms, 1) + " ms)", 340, 12, 260, 14, Justification::centredLeft);
    auto pk = [] (float v) { return v <= -119.0f ? String ("-inf") : String (v, 1); };
    g.drawText ("IN " + pk (inPk) + "  OUT " + pk (outPk) + " dBFS   MAX CUT " + String (maxRed, 1) + " dB", 340, 28, 300, 14, Justification::centredLeft);
    g.setColour (panelEdge); g.drawHorizontalLine (56, 0.0f, (float) designW);

    auto box = [&] (Rectangle<int> a, const char* title)
    {
        g.setColour (panel); g.fillRoundedRectangle (a.toFloat(), 4.0f);
        g.setColour (panelEdge); g.drawRoundedRectangle (a.toFloat(), 4.0f, 1.0f);
        g.setColour (dim); g.setFont (FontOptions (12.0f, Font::bold));
        g.drawText (title, a.reduced (12, 6).removeFromTop (16), Justification::centredLeft);
    };
    box (dispBox, "SPECTRUM / REDUCTION");
    box (mainBox, "SUPPRESSION");
    box (timeBox, "TIMING");
    box (rangeBox, "FREQUENCY RANGE");
    box (outBox, "OUTPUT");
    for (size_t k = 0; k < knobs.size(); ++k)
    {
        g.setColour (k < 2 ? text : dim.brighter (0.4f)); g.setFont (FontOptions (k < 2 ? 13.0f : 11.0f, Font::bold));
        g.drawText (knobs[k].name, knobs[k].s.getBounds().withHeight (16).translated (0, -16), Justification::centred);
    }
}
