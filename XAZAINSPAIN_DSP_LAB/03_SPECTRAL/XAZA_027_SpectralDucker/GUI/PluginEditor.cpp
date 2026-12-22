#include "PluginEditor.h"

using namespace juce;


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
    XAZA_SCREEN;
    auto r = getLocalBounds().toFloat().reduced (0, 4);
    xazaui::screenFill (g, getLocalBounds());
    const float top = r.getY(), h = r.getHeight();
    auto yl = [&] (float db) { return jmap (jlimit (-90.0f, 0.0f, db), -90.0f, 0.0f, r.getBottom() - 12.0f, top + 4.0f); };
    auto xc = [&] (int b) { return r.getX() + (b + 0.5f) * r.getWidth() / (float) bands; };
    g.setFont (xazaui::uiFont (9.0f));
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
        g.setColour (dim); g.setFont (xazaui::uiFont (12.0f));
        g.drawText ("no sidechain signal: route a track to the Sidechain input", getLocalBounds(), Justification::centred);
    }
}

SpectralDuckerEditor::SpectralDuckerEditor (SpectralDuckerProcessor& p) : AudioProcessorEditor (p), proc (p), display (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);
    content.addAndMakeVisible (visual);
    content.addAndMakeVisible (assist);
    content.addAndMakeVisible (display);
    display.setTooltip ("Per 1/3 octave: main signal level (bars), sidechain level (line) and the cut applied to the main signal (0 to -24 dB from the top).");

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

    content.sendLookAndFeelChange();   // value boxes are created before the skin is known
    setResizable (true, true);
    setResizeLimits (fullW * 6 / 10, fullH * 6 / 10, fullW * 2, fullH * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) fullW / fullH);
    setSize (fullW, fullH);
    startTimerHz (30);
}

SpectralDuckerEditor::~SpectralDuckerEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void SpectralDuckerEditor::resized()
{
    content.setBounds (0, 0, fullW, fullH);
    assist.setBounds ({});   // not part of the arrangement
    content.setTransform (AffineTransform::scale ((float) getWidth() / fullW, (float) getHeight() / fullH));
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
    visual.place (content, Rectangle<int> (0, 56, designW, designH - 56).reduced (16, 12), { &dispBox, &mainBox, &timeBox, &rangeBox, &outBox });
    assist.place (16, fullH - assist.height, fullW - 32);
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
    g.addTransform (content.getTransform());
    lnf.paintFace (g, content, fullW, fullH, 300);
    g.setColour (faceInk); g.setFont (xazaui::uiFont (11.0f));
    const double ms = 1000.0 * proc.getLatencySamples() / jmax (1.0, proc.getSampleRate());
    g.drawText ("sidechain spectral ducking  |  latency " + String (proc.getLatencySamples()) + " smp (" + String (ms, 1) + " ms)", 300, 12, 320, 14, Justification::centredLeft);
    auto pk = [] (float v) { return v <= -119.0f ? String ("-inf") : String (v, 1); };
    g.drawText ("IN " + pk (inPk) + "  SC " + pk (scPk) + "  OUT " + pk (outPk) + " dBFS", 300, 28, 340, 14, Justification::centredLeft);

    auto box = [&] (Rectangle<int> a, const char* title)
    {
        panelBox (g, a, title);
    };
    box (dispBox, "MAIN / SIDECHAIN / CUT (1/3 octave)");
    box (mainBox, "DUCKING");
    box (timeBox, "TIMING / SPREAD");
    box (rangeBox, "FREQUENCY RANGE");
    box (outBox, "OUTPUT");
    for (size_t k = 0; k < knobs.size(); ++k)
    {
        g.setColour (k < 2 ? text : dim); g.setFont (xazaui::uiFont (k < 2 ? 13.0f : 11.0f, Font::bold));
        g.drawText (knobs[k].name, knobs[k].s.getBounds().withHeight (16).translated (0, -16), Justification::centred);
    }
}
