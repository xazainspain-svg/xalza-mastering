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
        // gain-reduction meter: 0 .. -24 dB, grows downwards
        const float d = gr[(size_t) b];
        const float norm = jlimit (0.0f, 1.0f, -d / 24.0f);
        auto bar = Rectangle<float> (reg.getCentreX() - 9.0f, meterTop, 18.0f, 56.0f);
        xazaui::screenFill (g, bar);
        g.setColour (bandColours[b]);
        g.fillRect (bar.withHeight (bar.getHeight() * norm));
        g.setColour (text); g.setFont (xazaui::uiFont (9.5f));
        g.drawText (d < -0.05f ? String (d, 1) : String ("0.0"), bar.translated (16.0f, 0.0f).withWidth (40.0f).toNearestInt(), Justification::centredLeft);
        g.setColour (audible ? text : dim); g.setFont (xazaui::uiFont (12.0f, Font::bold));
        g.drawText ("BAND " + String (b + 1), reg.reduced (6.0f, 8.0f).toNearestInt(), Justification::centredTop);
        g.setFont (xazaui::uiFont (11.0f));
        g.setColour (bandColours[b]);
        const String info = bp.on ? String (bp.thresholdDb, 1) + " dB  " + String (bp.ratio, 1) + ":1" : String ("OFF");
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
MultibandCompEditor::MultibandCompEditor (MultibandCompProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);
    content.addAndMakeVisible (visual);
    content.addAndMakeVisible (assist);
    content.addAndMakeVisible (display);
    display.setTooltip ("Drag a vertical line to move a crossover. Bars: gain reduction of each band (0 to -24 dB).");
    for (int b = 0; b < xaza::mbcomp::maxBands; ++b)
    {
        auto& u = bands[(size_t) b];
        setupToggle (u.on, MultibandCompProcessor::bandId (b, "on"), "ON", "Band compression on/off. Off: the band passes uncompressed (still phase-aligned).");
        setupToggle (u.solo, MultibandCompProcessor::bandId (b, "solo"), "SOLO", "Listen to this band only.");
        setupKnob (u.thr, MultibandCompProcessor::bandId (b, "thr"), "THRESH", "Level above which this band is compressed.");
        setupKnob (u.ratio, MultibandCompProcessor::bandId (b, "ratio"), "RATIO", "Compression ratio above the threshold.");
        setupKnob (u.makeup, MultibandCompProcessor::bandId (b, "makeup"), "MAKEUP", "Gain added to this band after compression.");
        setupKnob (u.attack, MultibandCompProcessor::bandId (b, "att"), "ATTACK", "How fast the gain reduction starts.");
        setupKnob (u.release, MultibandCompProcessor::bandId (b, "rel"), "RELEASE", "How fast the gain recovers.");
    }
    setupKnob (knee, "knee", "KNEE", "Soft-knee width (all bands).");
    setupKnob (detector, "detector", "DETECTOR", "0 % = peak, 100 % = RMS (10 ms, sine-calibrated).");
    setupKnob (link, "link", "LINK", "Stereo link: 100 % = both channels get the same gain (Stereo mode only).");
    setupKnob (mix, "mix", "MIX", "Parallel blend with the clean (band-split, phase-aligned) signal.");
    setupKnob (output, "output", "OUTPUT", "Final output level.");
    setupToggle (delta, "delta", "DELTA", "Listen only to what the compression removes.");
    setupChoice (numBands, "bands", "Number of bands (changing it restarts the crossovers).");
    setupChoice (stereo, "stereo", "Stereo: left/right (linked by LINK). Mid/Side: mid and side are compressed independently.");
    int id = 1;
    for (const auto& fp : MultibandCompProcessor::factoryPresets()) presets.addItem (fp.name, id++);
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

MultibandCompEditor::~MultibandCompEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void MultibandCompEditor::setupKnob (Knob& k, const String& id, const String& name, const String& tip)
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

void MultibandCompEditor::setupToggle (Toggle& t, const String& id, const String& name, const String& tip)
{
    t.button.setButtonText (name);
    t.button.setTooltip (tip);
    content.addAndMakeVisible (t.button);
    t.attachment = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.state, id, t.button);
}

void MultibandCompEditor::setupChoice (Choice& c, const String& id, const String& tip)
{
    if (auto* p = dynamic_cast<AudioParameterChoice*> (proc.state.getParameter (id)))
        c.box.addItemList (p->choices, 1);
    c.box.setTooltip (tip);
    content.addAndMakeVisible (c.box);
    c.attachment = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (proc.state, id, c.box);
}

void MultibandCompEditor::resized()
{
    content.setBounds (0, 0, fullW, fullH);
    assist.setBounds ({});   // not part of the arrangement
    content.setTransform (AffineTransform::scale ((float) getWidth() / fullW, (float) getHeight() / fullH));

    auto header = Rectangle<int> (0, 0, designW, 56).reduced (16, 13);
    presets.setBounds (header.removeFromRight (200));
    header.removeFromRight (10);
    delta.button.setBounds (header.removeFromRight (70));
    header.removeFromRight (8);
    stereo.box.setBounds (header.removeFromRight (100));
    header.removeFromRight (8);
    numBands.box.setBounds (header.removeFromRight (56));

    auto body = Rectangle<int> (0, 56, designW, designH - 56).reduced (16, 10);
    auto top = body.removeFromTop (200);
    globalArea = top.removeFromRight (270);
    top.removeFromRight (10);
    display.setBounds (top);
    auto placeKnob = [] (Knob& k, Rectangle<int> r) { k.label.setBounds (r.removeFromTop (14)); k.slider.setBounds (r); };
    auto ga = globalArea.reduced (6, 22);
    const int gw = ga.getWidth() / 3, gh = ga.getHeight() / 2;
    Knob* gk[] = { &knee, &detector, &link, &mix, &output };
    for (int k = 0; k < 5; ++k) placeKnob (*gk[k], Rectangle<int> (ga.getX() + (k % 3) * gw, ga.getY() + (k / 3) * gh, gw, gh).reduced (2));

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
        u.curve = inner.removeFromTop (84);
        inner.removeFromTop (4);
        auto k1 = inner.removeFromTop (inner.getHeight() / 2);
        const int kw = k1.getWidth() / 3;
        placeKnob (u.thr, k1.removeFromLeft (kw));
        placeKnob (u.ratio, k1.removeFromLeft (kw));
        placeKnob (u.makeup, k1);
        auto k2 = inner.withTrimmedLeft (kw / 2).withTrimmedRight (kw / 2);
        placeKnob (u.attack, k2.removeFromLeft (kw));
        placeKnob (u.release, k2);
    }
    std::vector<Rectangle<int>*> blocks { &globalArea };
    for (auto& u : bands) { blocks.push_back (&u.area); blocks.push_back (&u.curve); }
    visual.place (content, Rectangle<int> (0, 56, designW, designH - 56).reduced (16, 10), blocks);
    assist.place (16, fullH - assist.height, fullW - 32);
}

void MultibandCompEditor::timerCallback()
{
    auto& m = proc.meters();
    auto fall = [] (float current, float v) { return v >= current ? v : jmax (v, current - 1.5f); };
    inPeak = fall (inPeak, m.inputPeakDb.load());
    outPk = fall (outPk, m.outputPeakDb.load());
    for (int b = 0; b < xaza::mbcomp::maxBands; ++b)
    {
        const float g = m.grDb[(size_t) b].load();
        auto& cur = display.gr[(size_t) b];
        cur = g <= cur ? g : jmin (0.0f, cur + 0.8f);
        bands[(size_t) b].level = fall (bands[(size_t) b].level, m.levelDb[(size_t) b].load());
    }
    const int nb = proc.readParams().numBands;
    if (nb != shownBands)
    {
        shownBands = nb;
        for (int b = 0; b < xaza::mbcomp::maxBands; ++b)
        {
            auto& u = bands[(size_t) b];
            const bool en = b < nb;
            for (auto* c : std::initializer_list<Component*> { &u.on.button, &u.solo.button, &u.thr.slider, &u.ratio.slider, &u.makeup.slider, &u.attack.slider, &u.release.slider })
                c->setEnabled (en);
        }
    }
    display.repaint();
    repaint();
}

void MultibandCompEditor::paint (Graphics& g)
{
    using namespace xazaui;
    g.addTransform (content.getTransform());
    lnf.paintFace (g, content, fullW, fullH, 290);
    g.setColour (faceInk); g.setFont (xazaui::uiFont (11.0f));
    g.drawText ("LR4 bands  |  0 latency", 290, 12, 200, 14, Justification::centredLeft);
    g.drawText ("IN " + (inPeak <= -119.0f ? String ("-inf") : String (inPeak, 1)) + "   OUT " + (outPk <= -119.0f ? String ("-inf") : String (outPk, 1)) + " dBFS", 290, 28, 220, 14, Justification::centredLeft);

    const auto p = proc.readParams();
    for (int b = 0; b < xaza::mbcomp::maxBands; ++b)
    {
        const auto& u = bands[(size_t) b];
        const bool en = b < p.numBands;
        const auto& bp = p.bands[(size_t) b];
        { const Graphics::ScopedSaveState save (g); g.setOpacity (1.0f); panelBox (g, u.area); if (! en) { g.setColour (background.withAlpha (0.35f)); g.fillRoundedRectangle (u.area.toFloat(), identity.radius); } }
        g.setColour (en ? xazaui::onPanel (bandColours[b]) : dim); g.setFont (xazaui::uiFont (12.0f, Font::bold));
        g.drawText ("BAND " + String (b + 1), u.area.getX() + 10, u.area.getY() + 8, 60, 26, Justification::centredLeft);

        // static curve (input dB -> output dB, -60..0), from the same gain computer as the DSP, + live band level
        auto cr = u.curve.toFloat();
        XAZA_SCREEN;
        xazaui::screenFill (g, cr);
        g.setColour (panelEdge); g.drawRect (cr);
        g.drawLine (cr.getX(), cr.getBottom(), cr.getRight(), cr.getY(), 0.5f);
        if (en)
        {
            auto map = [&] (double inDb, double outDb) { return Point<float> (jmap ((float) inDb, -60.0f, 0.0f, cr.getX() + 2, cr.getRight() - 2),
                                                                               jmap ((float) jlimit (-60.0, 0.0, outDb), -60.0f, 0.0f, cr.getBottom() - 2, cr.getY() + 2)); };
            Path curve;
            for (int i = 0; i <= 120; ++i)
            {
                const double x = -60.0 + 60.0 * i / 120.0;
                const double y = x + (bp.on ? xaza::mbcomp::bandGainDb (x, bp, p.kneeDb) : 0.0);
                if (i == 0) curve.startNewSubPath (map (x, y)); else curve.lineTo (map (x, y));
            }
            g.setColour (bp.on ? bandColours[b] : dim); g.strokePath (curve, PathStrokeType (1.8f));
            if (u.level > -60.0f)
            {
                const double y = u.level + (bp.on ? xaza::mbcomp::bandGainDb (u.level, bp, p.kneeDb) : 0.0);
                g.setColour (text); g.fillEllipse (Rectangle<float> (6.0f, 6.0f).withCentre (map (u.level, y)));
            }
            g.setColour (dim); g.setFont (xazaui::uiFont (9.5f));
            g.drawText ("in/out dB", cr.reduced (4).toNearestInt(), Justification::topLeft);
        }
    }

    auto ga = globalArea.toFloat();
    panelBox (g, ga);
    g.setColour (dim); g.setFont (xazaui::uiFont (12.0f, Font::bold));
    g.drawText ("GLOBAL", globalArea.reduced (10, 4).removeFromTop (16), Justification::centredLeft);
}
