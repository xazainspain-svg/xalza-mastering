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

// ---------------------------------------------------------------- band display
namespace
{
const Colour bandColours[4] = { Colour (0xff3fa7ff), Colour (0xff2fd67b), Colour (0xffe0b341), Colour (0xffd96bff) };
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
        g.setColour (background); g.fillRect (bar);
        g.setColour (bandColours[b]);
        g.fillRect (bar.withHeight (bar.getHeight() * norm));
        g.setColour (text); g.setFont (FontOptions (9.5f));
        g.drawText (d < -0.05f ? String (d, 1) : String ("0.0"), bar.translated (16.0f, 0.0f).withWidth (40.0f).toNearestInt(), Justification::centredLeft);
        g.setColour (audible ? text : dim); g.setFont (FontOptions (12.0f, Font::bold));
        g.drawText ("BAND " + String (b + 1), reg.reduced (6.0f, 8.0f).toNearestInt(), Justification::centredTop);
        g.setFont (FontOptions (11.0f));
        g.setColour (bandColours[b]);
        const String info = bp.on ? String (bp.thresholdDb, 1) + " dB  " + String (bp.ratio, 1) + ":1" : String ("OFF");
        g.drawText (info, reg.reduced (6.0f, 26.0f).toNearestInt(), Justification::centredTop);
    }
    // grid + crossovers
    g.setFont (FontOptions (10.0f));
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
        g.setColour (text); g.setFont (FontOptions (10.0f, Font::bold));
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
    content.addAndMakeVisible (display);
    display.setTooltip ("Drag a green line to move a crossover. Bars: gain reduction of each band (0 to -24 dB).");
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

    setResizable (true, true);
    setResizeLimits (designW * 6 / 10, designH * 6 / 10, designW * 2, designH * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) designW / designH);
    setSize (designW, designH);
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
    k.label.setFont (FontOptions (10.5f, Font::bold));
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
    content.setBounds (0, 0, designW, designH);
    content.setTransform (AffineTransform::scale ((float) getWidth() / designW, (float) getHeight() / designH));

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
    g.fillAll (background);
    g.addTransform (content.getTransform());

    g.setColour (text); g.setFont (FontOptions (19.0f, Font::bold));
    g.drawText ("XAZA MULTIBAND COMP", 16, 8, 360, 24, Justification::centredLeft);
    g.setColour (green); g.setFont (FontOptions (10.0f));
    g.drawText ("XAZAINSPAIN AUDIO TECHNOLOGIES", 16, 30, 300, 14, Justification::centredLeft);
    g.setColour (dim); g.setFont (FontOptions (11.0f));
    g.drawText ("LR4 bands  |  0 latency", 290, 12, 200, 14, Justification::centredLeft);
    g.drawText ("IN " + (inPeak <= -119.0f ? String ("-inf") : String (inPeak, 1)) + "   OUT " + (outPk <= -119.0f ? String ("-inf") : String (outPk, 1)) + " dBFS", 290, 28, 220, 14, Justification::centredLeft);
    g.setColour (panelEdge); g.drawHorizontalLine (56, 0.0f, (float) designW);

    const auto p = proc.readParams();
    for (int b = 0; b < xaza::mbcomp::maxBands; ++b)
    {
        const auto& u = bands[(size_t) b];
        const bool en = b < p.numBands;
        const auto& bp = p.bands[(size_t) b];
        g.setColour (panel.withAlpha (en ? 1.0f : 0.4f)); g.fillRoundedRectangle (u.area.toFloat(), 4.0f);
        g.setColour (en ? bandColours[b].withAlpha (0.7f) : panelEdge); g.drawRoundedRectangle (u.area.toFloat(), 4.0f, 1.0f);
        g.setColour (en ? bandColours[b] : dim); g.setFont (FontOptions (12.0f, Font::bold));
        g.drawText ("BAND " + String (b + 1), u.area.getX() + 10, u.area.getY() + 8, 60, 26, Justification::centredLeft);

        // static curve (input dB -> output dB, -60..0), from the same gain computer as the DSP, + live band level
        auto cr = u.curve.toFloat();
        g.setColour (background); g.fillRect (cr);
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
            g.setColour (dim); g.setFont (FontOptions (9.5f));
            g.drawText ("in/out dB", cr.reduced (4).toNearestInt(), Justification::topLeft);
        }
    }

    auto ga = globalArea.toFloat();
    g.setColour (panel); g.fillRoundedRectangle (ga, 4.0f);
    g.setColour (panelEdge); g.drawRoundedRectangle (ga, 4.0f, 1.0f);
    g.setColour (dim); g.setFont (FontOptions (12.0f, Font::bold));
    g.drawText ("GLOBAL", globalArea.reduced (10, 4).removeFromTop (16), Justification::centredLeft);
}
