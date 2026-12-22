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

void DuckDisplay::refresh()
{
    bands = proc.engine.numBandsUsed.load();
    hasSc = proc.engine.sidechainPeakDb.load() > -119.0f;
    if (bands < 2)   // not prepared yet (no audio device)
    {
        bands = xaza::duck::maxBands;
        mainLv.fill (-120.0f); scLv.fill (-120.0f); cut.fill (0.0f); held.fill (0.0f);
        repaint();
        return;
    }
    for (int b = 0; b < bands; ++b)
    {
        mainLv[(size_t) b] = proc.engine.mainDb[(size_t) b].load (std::memory_order_relaxed);
        scLv[(size_t) b] = proc.engine.sidechainDb[(size_t) b].load (std::memory_order_relaxed);
        const float c = proc.engine.cutDb[(size_t) b].load (std::memory_order_relaxed);
        cut[(size_t) b] = c;
        held[(size_t) b] = c <= held[(size_t) b] ? c : jmin (0.0f, held[(size_t) b] + 0.3f);
    }
    repaint();
}

void DuckDisplay::paint (Graphics& g)
{
    using namespace xazaui;
    auto r = getLocalBounds().toFloat().reduced (0, 4);
    g.setColour (background); g.fillRect (getLocalBounds());
    const float top = r.getY(), h = r.getHeight();
    auto yl = [&] (float db) { return jmap (jlimit (-90.0f, 0.0f, db), -90.0f, 0.0f, r.getBottom() - 12.0f, top + 4.0f); };
    auto xc = [&] (int b) { return r.getX() + (b + 0.5f) * r.getWidth() / (float) bands; };
    g.setFont (FontOptions (9.0f));
    for (float db : { -6.0f, -12.0f, -18.0f, -24.0f })
    {
        const float y = top + -db / 24.0f * h * 0.45f;
        g.setColour (panelEdge.withAlpha (0.6f)); g.drawHorizontalLine ((int) y, r.getX(), r.getRight());
        g.setColour (dim); g.drawText (String ((int) db), (int) r.getRight() - 28, (int) y - 10, 26, 10, Justification::centredRight);
    }
    const float bw = r.getWidth() / (float) bands * 0.62f;
    for (int b = 0; b < bands; ++b)
    {
        const double f = xaza::duck::bandCentre (b);
        if (b % 3 == 1) { g.setColour (dim); g.drawText (f >= 10000.0 ? String (roundToInt (f / 1000.0)) + "k" : (f >= 1000.0 ? String (roundToInt (f / 100.0) / 10.0) + "k" : String (roundToInt (f))), (int) xc (b) - 20, (int) r.getBottom() - 10, 40, 10, Justification::centred); }
        const float y = yl (mainLv[(size_t) b]);
        g.setColour (dim.withAlpha (0.4f));
        g.fillRect (xc (b) - bw * 0.5f, y, bw, r.getBottom() - 12.0f - y);
    }
    Path sp; bool started = false;
    for (int b = 0; b < bands; ++b)
    {
        const float y = yl (scLv[(size_t) b]);
        if (! started) { sp.startNewSubPath (xc (b), y); started = true; } else sp.lineTo (xc (b), y);
    }
    if (hasSc) { g.setColour (green.withAlpha (0.8f)); g.strokePath (sp, PathStrokeType (1.5f)); }
    Path cp; cp.startNewSubPath (r.getX(), top);
    for (int b = 0; b < bands; ++b) cp.lineTo (xc (b), top + jlimit (0.0f, 24.0f, -cut[(size_t) b]) / 24.0f * h * 0.45f);
    cp.lineTo (r.getRight(), top); cp.closeSubPath();
    g.setColour (warn.withAlpha (0.35f)); g.fillPath (cp);
    Path hp;
    for (int b = 0; b < bands; ++b)
    {
        const float y = top + jlimit (0.0f, 24.0f, -held[(size_t) b]) / 24.0f * h * 0.45f;
        if (b == 0) hp.startNewSubPath (xc (b), y); else hp.lineTo (xc (b), y);
    }
    g.setColour (warn); g.strokePath (hp, PathStrokeType (1.5f));
    if (! hasSc)
    {
        g.setColour (dim); g.setFont (FontOptions (12.0f));
        g.drawText ("no sidechain signal: route a track to the Sidechain input", getLocalBounds(), Justification::centred);
    }
}

SpectralDuckerEditor::SpectralDuckerEditor (SpectralDuckerProcessor& p) : AudioProcessorEditor (p), proc (p), display (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);
    content.addAndMakeVisible (display);
    display.setTooltip ("Per 1/3 octave: main signal level (grey bars), sidechain level (green line) and the cut applied to the main signal (amber, 0 to -24 dB from the top).");

    preset.setTextWhenNothingSelected ("Presets");
    int id = 1; for (const auto& f : SpectralDuckerProcessor::factoryPresets()) preset.addItem (f.name, id++);
    preset.onChange = [this] { proc.applyFactoryPreset (preset.getSelectedId() - 1); };
    content.addAndMakeVisible (preset);

    const char* ids[] = { "amount", "threshold", "range", "attack", "release", "resolution", "low", "high", "mix", "output" };
    const char* names[] = { "AMOUNT", "THRESHOLD", "RANGE", "ATTACK", "RELEASE", "RESOLUTION", "LOW", "HIGH", "MIX", "OUTPUT" };
    const char* tips[] = { "dB of cut per dB the sidechain is above the threshold, in each band.",
                           "Sidechain band level where ducking starts (dBFS).",
                           "Largest cut at any frequency.",
                           "How fast the cut follows a rising sidechain.",
                           "How fast the cut lets go.",
                           "How far a cut spreads to neighbouring bands, in octaves (keeps its depth).",
                           "Lowest frequency ducked (4th-order edge).",
                           "Highest frequency ducked (4th-order edge).",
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
    delta.setTooltip ("Listen only to what is removed from the main signal.");
    content.addAndMakeVisible (delta);

    setResizable (true, true);
    setResizeLimits (designW * 6 / 10, designH * 6 / 10, designW * 2, designH * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) designW / designH);
    setSize (designW, designH);
    startTimerHz (30);
}

SpectralDuckerEditor::~SpectralDuckerEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void SpectralDuckerEditor::resized()
{
    content.setBounds (0, 0, designW, designH);
    content.setTransform (AffineTransform::scale ((float) getWidth() / designW, (float) getHeight() / designH));
    auto header = Rectangle<int> (0, 0, designW, 56).reduced (16, 14);
    preset.setBounds (header.removeFromRight (200));
    header.removeFromRight (12);
    delta.setBounds (header.removeFromRight (70));

    auto body = Rectangle<int> (0, 56, designW, designH - 56).reduced (16, 12);
    auto controls = body.removeFromBottom (240);
    body.removeFromBottom (12);
    dispBox = body;
    display.setBounds (dispBox.reduced (10).withTrimmedTop (16));
    mainBox = controls.removeFromLeft (290); controls.removeFromLeft (12);
    outBox = controls.removeFromRight (180); controls.removeFromRight (12);
    timeBox = controls.removeFromLeft (290); controls.removeFromLeft (12);
    rangeBox = controls;

    auto place = [this] (int k, Rectangle<int> r) { r.removeFromTop (16); knobs[(size_t) k].s.setBounds (r); };
    auto row = [&] (Rectangle<int> box, std::initializer_list<int> ks)
    {
        auto b = box.reduced (10).withTrimmedTop (18);
        const int cw = b.getWidth() / (int) ks.size();
        for (int k : ks) place (k, b.removeFromLeft (cw).reduced (3, 6));
    };
    row (mainBox, { 0, 1, 2 });
    row (timeBox, { 3, 4, 5 });
    row (rangeBox, { 6, 7 });
    row (outBox, { 8, 9 });
}

void SpectralDuckerEditor::timerCallback()
{
    auto fall = [] (float c, float v) { return v >= c ? v : jmax (v, c - 1.5f); };
    inPk = fall (inPk, proc.engine.inputPeakDb.load());
    outPk = fall (outPk, proc.engine.outputPeakDb.load());
    scPk = fall (scPk, proc.engine.sidechainPeakDb.load());
    display.refresh();
    repaint();
}

void SpectralDuckerEditor::paint (Graphics& g)
{
    using namespace xazaui;
    g.fillAll (background);
    g.addTransform (content.getTransform());
    g.setColour (text); g.setFont (FontOptions (19.0f, Font::bold));
    g.drawText ("XAZA SPECTRAL DUCKER", 16, 8, 340, 24, Justification::centredLeft);
    g.setColour (green); g.setFont (FontOptions (10.0f));
    g.drawText ("XAZAINSPAIN AUDIO TECHNOLOGIES", 16, 30, 300, 14, Justification::centredLeft);
    g.setColour (dim); g.setFont (FontOptions (11.0f));
    const double ms = 1000.0 * proc.getLatencySamples() / jmax (1.0, proc.getSampleRate());
    g.drawText ("sidechain spectral ducking  |  latency " + String (proc.getLatencySamples()) + " smp (" + String (ms, 1) + " ms)", 300, 12, 320, 14, Justification::centredLeft);
    auto pk = [] (float v) { return v <= -119.0f ? String ("-inf") : String (v, 1); };
    g.drawText ("IN " + pk (inPk) + "  SC " + pk (scPk) + "  OUT " + pk (outPk) + " dBFS", 300, 28, 340, 14, Justification::centredLeft);
    g.setColour (panelEdge); g.drawHorizontalLine (56, 0.0f, (float) designW);

    auto box = [&] (Rectangle<int> a, const char* title)
    {
        g.setColour (panel); g.fillRoundedRectangle (a.toFloat(), 4.0f);
        g.setColour (panelEdge); g.drawRoundedRectangle (a.toFloat(), 4.0f, 1.0f);
        g.setColour (dim); g.setFont (FontOptions (12.0f, Font::bold));
        g.drawText (title, a.reduced (12, 6).removeFromTop (16), Justification::centredLeft);
    };
    box (dispBox, "MAIN / SIDECHAIN / CUT (1/3 octave)");
    box (mainBox, "DUCKING");
    box (timeBox, "TIMING / SPREAD");
    box (rangeBox, "FREQUENCY RANGE");
    box (outBox, "OUTPUT");
    for (size_t k = 0; k < knobs.size(); ++k)
    {
        g.setColour (k < 2 ? text : dim.brighter (0.4f)); g.setFont (FontOptions (k < 2 ? 13.0f : 11.0f, Font::bold));
        g.drawText (knobs[k].name, knobs[k].s.getBounds().withHeight (16).translated (0, -16), Justification::centred);
    }
}
