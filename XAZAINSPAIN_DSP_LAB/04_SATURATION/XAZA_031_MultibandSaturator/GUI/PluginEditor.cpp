#include "PluginEditor.h"

using namespace juce;


// ---------------------------------------------------------------- band display
namespace
{
const Colour bandColours[4] = { xazaui::serB, xazaui::scr::green, xazaui::serA, xazaui::serC };
constexpr double fLo = 20.0, fHi = 20000.0;
}

float BandDisplay::xForFreq (double f) const
{
    return (float) (std::log (jlimit (fLo, fHi, f) / fLo) / std::log (fHi / fLo)) * (float) getWidth();
}

double BandDisplay::freqForX (float x) const
{
    return fLo * std::pow (fHi / fLo, (double) jlimit (0.0f, 1.0f, x / (float) getWidth()));
}

int BandDisplay::hitCrossover (float x) const
{
    const auto p = proc.readParams();
    int best = -1; float bestD = 8.0f;
    for (int i = 0; i < p.numBands - 1; ++i)
    {
        const float d = std::abs (x - xForFreq (p.crossoverHz[(size_t) i]));
        if (d < bestD) { bestD = d; best = i; }
    }
    return best;
}

void BandDisplay::mouseMove (const MouseEvent& e)
{
    setMouseCursor (hitCrossover (e.position.x) >= 0 ? MouseCursor::LeftRightResizeCursor : MouseCursor::NormalCursor);
}

void BandDisplay::mouseDown (const MouseEvent& e)
{
    dragging = hitCrossover (e.position.x);
    if (dragging >= 0)
        if (auto* prm = proc.state.getParameter ("xo" + String (dragging + 1))) prm->beginChangeGesture();
}

void BandDisplay::mouseDrag (const MouseEvent& e)
{
    if (dragging < 0) return;
    if (auto* prm = proc.state.getParameter ("xo" + String (dragging + 1)))
        prm->setValueNotifyingHost (prm->convertTo0to1 ((float) freqForX (e.position.x)));
}

void BandDisplay::mouseUp (const MouseEvent&)
{
    if (dragging >= 0)
        if (auto* prm = proc.state.getParameter ("xo" + String (dragging + 1))) prm->endChangeGesture();
    dragging = -1;
}

void BandDisplay::paint (Graphics& g)
{
    using namespace xazaui;
    XAZA_SCREEN;
    const auto p = proc.readParams();
    auto r = getLocalBounds().toFloat();
    g.setColour (panel); g.fillRoundedRectangle (r, 4.0f);

    // effective (ordered) crossovers, as the engine uses them
    std::array<double, 3> xo = p.crossoverHz;
    for (int i = 1; i < 3; ++i) xo[(size_t) i] = std::max (xo[(size_t) i], xo[(size_t) (i - 1)] * 1.26);
    float edges[5] = { 0.0f };
    for (int i = 0; i < p.numBands - 1; ++i) edges[i + 1] = xForFreq (xo[(size_t) i]);
    edges[p.numBands] = r.getRight();

    bool anySolo = false;
    for (int b = 0; b < p.numBands; ++b) anySolo = anySolo || p.bands[(size_t) b].solo;
    const float meterTop = r.getBottom() - 70.0f;
    for (int b = 0; b < p.numBands; ++b)
    {
        const auto& bp = p.bands[(size_t) b];
        const bool audible = ! anySolo || bp.solo;
        auto reg = Rectangle<float> (edges[b], r.getY(), edges[b + 1] - edges[b], r.getHeight());
        g.setColour (bandColours[b].withAlpha (audible ? (bp.on ? 0.13f : 0.05f) : 0.02f));
        g.fillRect (reg);
        // drive meter: how far above 0 dBFS the band is pushed into the curve (0 .. +24 dB)
        const float d = drive[(size_t) b];
        const float norm = jlimit (0.0f, 1.0f, (d + 24.0f) / 48.0f);
        auto bar = Rectangle<float> (reg.getCentreX() - 9.0f, meterTop, 18.0f, 56.0f);
        xazaui::screenFill (g, bar);
        g.setColour (d > 0.0f ? warn : bandColours[b]);
        g.fillRect (bar.withTrimmedTop (bar.getHeight() * (1.0f - norm)));
        g.setColour (dim); g.drawHorizontalLine ((int) (bar.getY() + bar.getHeight() * 0.5f), bar.getX() - 3, bar.getRight() + 3);
        g.setColour (audible ? text : dim); g.setFont (xazaui::uiFont (12.0f, Font::bold));
        g.drawText ("BAND " + String (b + 1), reg.reduced (6.0f, 8.0f).toNearestInt(), Justification::centredTop);
        g.setFont (xazaui::uiFont (11.0f));
        g.setColour (bandColours[b]);
        const String info = bp.on ? String (bp.driveDb, 1) + " dB " + StringArray { "Soft", "Warm", "Smooth", "Knee", "Hard" }[(int) bp.character] : String ("OFF");
        g.drawText (info, reg.reduced (6.0f, 26.0f).toNearestInt(), Justification::centredTop);
    }
    // grid + crossovers
    g.setFont (xazaui::uiFont (10.0f));
    for (double f : { 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0 })
    {
        const float x = xForFreq (f);
        g.setColour (panelEdge.withAlpha (0.6f)); g.drawVerticalLine ((int) x, r.getY() + 46.0f, meterTop - 6.0f);
        g.setColour (dim.withAlpha (0.8f));
        g.drawText (f >= 1000.0 ? String ((int) (f / 1000.0)) + "k" : String ((int) f), (int) x - 20, (int) r.getBottom() - 14, 40, 12, Justification::centred);
    }
    for (int i = 0; i < p.numBands - 1; ++i)
    {
        const float x = edges[i + 1];
        g.setColour (i == dragging ? text : green); g.drawLine (x, r.getY() + 4.0f, x, r.getBottom() - 16.0f, 2.0f);
        g.setColour (text); g.setFont (xazaui::uiFont (10.0f, Font::bold));
        const double f = xo[(size_t) i];
        g.drawText (f >= 1000.0 ? String (f / 1000.0, 2) + " kHz" : String ((int) std::lround (f)) + " Hz",
                    (int) x - 34, (int) meterTop - 22, 68, 14, Justification::centred);
    }
    g.setColour (panelEdge); g.drawRoundedRectangle (r, 4.0f, 1.0f);
}

// ---------------------------------------------------------------- editor
MultibandSaturatorEditor::MultibandSaturatorEditor (MultibandSaturatorProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);
    content.addAndMakeVisible (visual);
    content.addAndMakeVisible (assist);
    content.addAndMakeVisible (display);
    display.setTooltip ("Drag a vertical line to move a crossover. Bars: how hard each band is driven into its curve (it changes colour above 0 dBFS).");
    for (int b = 0; b < xaza::mbsat::maxBands; ++b)
    {
        auto& u = bands[(size_t) b];
        setupToggle (u.on, MultibandSaturatorProcessor::bandId (b, "on"), "ON", "Band on/off. Off: the band passes clean (still phase-aligned).");
        setupToggle (u.solo, MultibandSaturatorProcessor::bandId (b, "solo"), "SOLO", "Listen to this band only.");
        setupChoice (u.character, MultibandSaturatorProcessor::bandId (b, "char"),
                     "Curve: Soft (tanh), Warm (cubic, gentle 3rd harmonic), Smooth (algebraic, softest knee), Knee (clean until near full scale), Hard (clipper).");
        setupKnob (u.drive, MultibandSaturatorProcessor::bandId (b, "drive"), "DRIVE", "Gain into the curve. With LEVEL COMP the small-signal level stays the same.");
        setupKnob (u.even, MultibandSaturatorProcessor::bandId (b, "even"), "EVEN", "Asymmetry: adds even harmonics (2nd, 4th...). 0 % = odd harmonics only.");
        setupKnob (u.mix, MultibandSaturatorProcessor::bandId (b, "mix"), "MIX", "Blend of the saturated band with the clean band (phase-aligned).");
        setupKnob (u.trim, MultibandSaturatorProcessor::bandId (b, "trim"), "TRIM", "Level of this band after saturation.");
    }
    setupKnob (mix, "mix", "MIX", "Global blend of the processed signal with the clean (band-split, aligned) signal.");
    setupKnob (output, "output", "OUTPUT", "Final output level.");
    setupToggle (levelcomp, "levelcomp", "LEVEL COMP", "Divides each band by its small-signal gain, so DRIVE changes the character, not the quiet-signal level. Loud peaks still come out lower.");
    setupToggle (delta, "delta", "DELTA", "Listen only to what the saturation adds or removes.");
    setupChoice (numBands, "bands", "Number of bands (changing it restarts the crossovers).");
    setupChoice (os, "os", "Oversampling: 2x economy, 4x default, 8x lowest aliasing. Latency is the same for all three.");
    int id = 1;
    for (const auto& fp : MultibandSaturatorProcessor::factoryPresets()) presets.addItem (fp.name, id++);
    presets.setTextWhenNothingSelected ("Factory presets");
    presets.onChange = [this] { proc.applyFactoryPreset (presets.getSelectedId() - 1); };
    content.addAndMakeVisible (presets);

    content.sendLookAndFeelChange();   // value boxes are created before the skin is known
    setResizable (true, true);
    setResizeLimits (fullW * 6 / 10, fullH * 6 / 10, fullW * 2, fullH * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) fullW / fullH);
    setSize (fullW, fullH);
    startTimerHz (30);
}

MultibandSaturatorEditor::~MultibandSaturatorEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void MultibandSaturatorEditor::setupKnob (Knob& k, const String& id, const String& name, const String& tip)
{
    k.slider.setTextBoxStyle (Slider::TextBoxBelow, false, 62, 16);
    k.slider.setTooltip (tip);
    k.label.setText (name, dontSendNotification);
    k.label.setJustificationType (Justification::centred);
    k.label.setFont (xazaui::uiFont (10.5f, Font::bold));
    content.addAndMakeVisible (k.slider);
    content.addAndMakeVisible (k.label);
    k.attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.state, id, k.slider);
}

void MultibandSaturatorEditor::setupToggle (Toggle& t, const String& id, const String& name, const String& tip)
{
    t.button.setButtonText (name);
    t.button.setTooltip (tip);
    content.addAndMakeVisible (t.button);
    t.attachment = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.state, id, t.button);
}

void MultibandSaturatorEditor::setupChoice (Choice& c, const String& id, const String& tip)
{
    if (auto* p = dynamic_cast<AudioParameterChoice*> (proc.state.getParameter (id)))
        c.box.addItemList (p->choices, 1);
    c.box.setTooltip (tip);
    content.addAndMakeVisible (c.box);
    c.attachment = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (proc.state, id, c.box);
}

void MultibandSaturatorEditor::resized()
{
    content.setBounds (0, 0, fullW, fullH);
    assist.setBounds ({});   // not part of the arrangement
    content.setTransform (AffineTransform::scale ((float) getWidth() / fullW, (float) getHeight() / fullH));

    auto header = Rectangle<int> (0, 0, designW, 56).reduced (16, 13);
    presets.setBounds (header.removeFromRight (200));
    header.removeFromRight (10);
    levelcomp.button.setBounds (header.removeFromRight (104));
    header.removeFromRight (8);
    os.box.setBounds (header.removeFromRight (64));
    header.removeFromRight (8);
    numBands.box.setBounds (header.removeFromRight (56));

    auto body = Rectangle<int> (0, 56, designW, designH - 56).reduced (16, 10);
    auto top = body.removeFromTop (200);
    auto right = top.removeFromRight (190);
    top.removeFromRight (10);
    display.setBounds (top);
    auto knobs = right.removeFromTop (116);
    auto placeKnob = [] (Knob& k, Rectangle<int> r) { k.label.setBounds (r.removeFromTop (14)); k.slider.setBounds (r); };
    placeKnob (mix, knobs.removeFromLeft (95).reduced (2));
    placeKnob (output, knobs.reduced (2));
    right.removeFromTop (4);
    delta.button.setBounds (right.removeFromTop (26).reduced (2, 0));
    right.removeFromTop (4);
    meterArea = right;

    body.removeFromTop (10);
    const int cw = body.getWidth() / 4;
    for (int b = 0; b < 4; ++b)
    {
        auto& u = bands[(size_t) b];
        auto col = body.removeFromLeft (cw).reduced (5, 0);
        u.area = col;
        auto inner = col.reduced (8, 8);
        auto row = inner.removeFromTop (26);
        row.removeFromLeft (64);   // "BAND n" painted here
        u.solo.button.setBounds (row.removeFromRight (52).reduced (1));
        row.removeFromRight (4);
        u.on.button.setBounds (row.removeFromRight (44).reduced (1));
        inner.removeFromTop (6);
        u.character.box.setBounds (inner.removeFromTop (24));
        inner.removeFromTop (6);
        u.curve = inner.removeFromTop (96);
        inner.removeFromTop (6);
        auto kr = inner.removeFromTop (84);
        const int kw = kr.getWidth() / 4;
        placeKnob (u.drive, kr.removeFromLeft (kw));
        placeKnob (u.even, kr.removeFromLeft (kw));
        placeKnob (u.mix, kr.removeFromLeft (kw));
        placeKnob (u.trim, kr);
    }
    std::vector<Rectangle<int>*> blocks { &meterArea };
    for (auto& u : bands) { blocks.push_back (&u.area); blocks.push_back (&u.curve); }
    visual.place (content, Rectangle<int> (0, 56, designW, designH - 56).reduced (16, 10), blocks);
    assist.place (16, fullH - assist.height, fullW - 32);
}

void MultibandSaturatorEditor::timerCallback()
{
    auto& m = proc.meters();
    auto fall = [] (float current, float v) { return v >= current ? v : jmax (v, current - 1.5f); };
    inPeak = fall (inPeak, m.inputPeakDb.load());
    outPk = fall (outPk, m.outputPeakDb.load());
    for (int b = 0; b < xaza::mbsat::maxBands; ++b) display.drive[(size_t) b] = fall (display.drive[(size_t) b], m.drivePeakDb[(size_t) b].load());
    const int nb = proc.readParams().numBands;
    if (nb != shownBands)
    {
        shownBands = nb;
        for (int b = 0; b < xaza::mbsat::maxBands; ++b)
        {
            auto& u = bands[(size_t) b];
            const bool en = b < nb;
            for (auto* c : std::initializer_list<Component*> { &u.on.button, &u.solo.button, &u.character.box, &u.drive.slider, &u.even.slider, &u.mix.slider, &u.trim.slider })
                c->setEnabled (en);
        }
    }
    display.repaint();
    repaint();
}

void MultibandSaturatorEditor::paint (Graphics& g)
{
    using namespace xazaui;
    g.addTransform (content.getTransform());
    lnf.paintFace (g, content, fullW, fullH, 360);
    g.setColour (faceInk); g.setFont (xazaui::uiFont (11.0f));
    g.drawText ("latency " + String (proc.getLatencySamples()) + " samples", 360, 20, 160, 16, Justification::centredLeft);

    const auto p = proc.readParams();
    for (int b = 0; b < xaza::mbsat::maxBands; ++b)
    {
        const auto& u = bands[(size_t) b];
        const bool en = b < p.numBands;
        const auto& bp = p.bands[(size_t) b];
        { const Graphics::ScopedSaveState save (g); g.setOpacity (1.0f); panelBox (g, u.area); if (! en) { g.setColour (background.withAlpha (0.35f)); g.fillRoundedRectangle (u.area.toFloat(), identity.radius); } }
        g.setColour (en ? xazaui::onPanel (bandColours[b]) : dim); g.setFont (xazaui::uiFont (12.0f, Font::bold));
        g.drawText ("BAND " + String (b + 1), u.area.getX() + 10, u.area.getY() + 8, 60, 26, Justification::centredLeft);

        // transfer curve of the band (input -1..1 -> output), drawn from the same function as the DSP
        auto cr = u.curve.toFloat();
        XAZA_SCREEN;
        xazaui::screenFill (g, cr);
        g.setColour (panelEdge); g.drawRect (cr);
        g.drawLine (cr.getX(), cr.getCentreY(), cr.getRight(), cr.getCentreY(), 0.5f);
        g.drawLine (cr.getCentreX(), cr.getY(), cr.getCentreX(), cr.getBottom(), 0.5f);
        if (en)
        {
            Path curve;
            const double scale = 1.0 / std::max (1.0e-3, std::abs (xaza::mbsat::bandTransfer (1.0, bp, p.levelComp)) + std::abs (xaza::mbsat::bandTransfer (-1.0, bp, p.levelComp))) * 2.0;
            const double ys = p.levelComp ? scale : 1.0;   // normalised view: the curve fills the box
            for (int i = 0; i <= 120; ++i)
            {
                const double x = -1.0 + 2.0 * i / 120.0;
                const double y = jlimit (-1.0, 1.0, xaza::mbsat::bandTransfer (x, bp, p.levelComp) * ys);
                const Point<float> pt (jmap ((float) x, -1.0f, 1.0f, cr.getX() + 2, cr.getRight() - 2), jmap ((float) y, -1.0f, 1.0f, cr.getBottom() - 2, cr.getY() + 2));
                if (i == 0) curve.startNewSubPath (pt); else curve.lineTo (pt);
            }
            g.setColour (bp.on ? bandColours[b] : dim); g.strokePath (curve, PathStrokeType (1.8f));
            g.setColour (dim); g.setFont (xazaui::uiFont (9.5f));
            g.drawText (p.levelComp ? "transfer (normalised)" : "transfer", cr.reduced (4).toNearestInt(), Justification::topLeft);
        }
    }

    // meters
    auto ma = meterArea.toFloat();
    panelBox (g, ma);
    auto row = [&] (int i, const String& name, float value)
    {
        auto r = ma.reduced (8.0f, 5.0f).withHeight (20.0f).translated (0, 21.0f * (float) i);
        g.setColour (dim); g.setFont (xazaui::uiFont (10.5f));
        g.drawText (name, r.withWidth (34.0f), Justification::centredLeft);
        g.setColour (text);
        g.drawText (value <= -119.0f ? String ("-inf") : String (value, 1), r.removeFromRight (40.0f), Justification::centredRight);
        auto bar = r.withTrimmedLeft (36.0f).reduced (2.0f, 6.0f);
        xazaui::screenFill (g, bar);
        g.setColour (value > -0.1f ? warn : green); g.fillRect (bar.withWidth (bar.getWidth() * jlimit (0.0f, 1.0f, (value + 60.0f) / 60.0f)));
    };
    row (0, "IN", inPeak);
    row (1, "OUT", outPk);
}
