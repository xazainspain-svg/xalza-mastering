#include "PluginEditor.h"

using namespace juce;


TruePeakLimiterEditor::TruePeakLimiterEditor (TruePeakLimiterProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);
    content.addAndMakeVisible (visual);
    content.addAndMakeVisible (assist);
    setupKnob (input, "input", "INPUT", "Gain into the limiter. More input = louder output, more gain reduction.");
    setupKnob (ceiling, "ceiling", "CEILING", "Maximum output level in true peak (dBTP), including the peaks between samples.");
    setupKnob (release, "release", "RELEASE", "How fast the gain recovers after a peak. Short = louder and denser, long = smoother.");
    setupKnob (adaptive, "adaptive", "ADAPTIVE", "Program-dependent release: sustained gain reduction is held at its average "
                                                 "(less low-frequency distortion), short peaks still recover at the Release time.");
    setupKnob (lookahead, "lookahead", "LOOKAHEAD", "How early the limiter sees a peak. Short keeps more punch, long is smoother. "
                                                    "The plugin latency does not change.");
    setupKnob (link, "link", "LINK", "Stereo link. 100 % = same gain on both channels (stable image), lower = each side limited more independently.");
    setupToggle (delta, "delta", "DELTA", "Listen to what the limiter removes.");
    setupToggle (match, "match", "GAIN MATCH", "Turns the output down by the Input gain, to compare at equal level.");
    setupChoice (os, "os", "Oversampling of the main limiting stage. The true-peak guard is always active.");
    int id = 1;
    for (const auto& fp : TruePeakLimiterProcessor::factoryPresets()) presets.addItem (fp.name, id++);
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

TruePeakLimiterEditor::~TruePeakLimiterEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void TruePeakLimiterEditor::setupKnob (Knob& k, const char* id, const char* name, const char* tip)
{
    k.slider.setTextBoxStyle (Slider::TextBoxBelow, false, 86, 18);
    k.slider.setTooltip (tip);
    k.label.setText (name, dontSendNotification);
    k.label.setJustificationType (Justification::centred);
    k.label.setFont (xazaui::uiFont (11.0f, Font::bold));
    content.addAndMakeVisible (k.slider);
    content.addAndMakeVisible (k.label);
    k.attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.state, id, k.slider);
}

void TruePeakLimiterEditor::setupToggle (Toggle& t, const char* id, const char* name, const char* tip)
{
    t.button.setButtonText (name);
    t.button.setTooltip (tip);
    content.addAndMakeVisible (t.button);
    t.attachment = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.state, id, t.button);
}

void TruePeakLimiterEditor::setupChoice (Choice& c, const char* id, const char* tip)
{
    if (auto* p = dynamic_cast<AudioParameterChoice*> (proc.state.getParameter (id)))
        c.box.addItemList (p->choices, 1);
    c.box.setTooltip (tip);
    content.addAndMakeVisible (c.box);
    c.attachment = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (proc.state, id, c.box);
}

void TruePeakLimiterEditor::resized()
{
    content.setBounds (0, 0, fullW, fullH);
    assist.setBounds ({});   // not part of the arrangement
    content.setTransform (AffineTransform::scale ((float) getWidth() / fullW, (float) getHeight() / fullH));

    auto header = Rectangle<int> (0, 0, designW, 56).reduced (16, 12);
    presets.setBounds (header.removeFromRight (210));
    header.removeFromRight (10);
    os.box.setBounds (header.removeFromRight (70));

    auto body = Rectangle<int> (0, 56, designW, designH - 56).reduced (16, 10);
    auto placeKnob = [] (Knob& k, Rectangle<int> r) { k.label.setBounds (r.removeFromTop (16)); k.slider.setBounds (r); };

    auto left = body.removeFromLeft (120);
    placeKnob (input, left.removeFromTop (left.getHeight() / 2).reduced (0, 6));
    placeKnob (ceiling, left.reduced (0, 6));

    auto right = body.removeFromRight (240);
    auto k1 = right.removeFromTop (118), k2 = right.removeFromTop (118);
    placeKnob (release, k1.removeFromLeft (120)); placeKnob (adaptive, k1);
    placeKnob (lookahead, k2.removeFromLeft (120)); placeKnob (link, k2);
    auto toggles = right.removeFromTop (34).reduced (4, 3);
    delta.button.setBounds (toggles.removeFromLeft (toggles.getWidth() / 2).reduced (2, 0));
    match.button.setBounds (toggles.reduced (2, 0));
    meterArea = right.reduced (4, 4);

    historyArea = body.reduced (12, 0);
    visual.place (content, Rectangle<int> (0, 56, designW, designH - 56).reduced (16, 10), { &historyArea, &meterArea });
    assist.place (16, fullH - assist.height, fullW - 32);
}

void TruePeakLimiterEditor::timerCallback()
{
    auto& m = proc.meters();
    auto fall = [] (float current, float v) { return v >= current ? v : jmax (v, current - 1.5f); };
    inPeak = fall (inPeak, m.inputPeakDb.load());
    outTp = fall (outTp, m.outputTruePeakDb.load());
    const float g = m.gainReductionDb.load();
    gr = g <= gr ? g : jmin (0.0f, gr + 0.75f);
    if (g < grHold || --grHoldFrames <= 0) { grHold = g; grHoldFrames = 60; }
    guardDb = m.guardDb.load();
    lufsS = m.shortTermLufs.load();
    const int w = proc.historyWrite.load (std::memory_order_acquire);
    for (int i = 0; i < TruePeakLimiterProcessor::historySize; ++i)
    {
        const auto& h = proc.history[(size_t) ((w + i) % TruePeakLimiterProcessor::historySize)];
        hist[(size_t) i] = { h.inDb.load (std::memory_order_relaxed), h.outDb.load (std::memory_order_relaxed), h.grDb.load (std::memory_order_relaxed) };
    }
    repaint();
}

void TruePeakLimiterEditor::paint (Graphics& g)
{
    using namespace xazaui;
    g.addTransform (content.getTransform());
    lnf.paintFace (g, content, fullW, fullH, 360);
    const double latMs = 1000.0 * proc.latencySamples() / jmax (1.0, proc.getSampleRate());
    g.setColour (faceInk); g.setFont (xazaui::uiFont (11.0f));
    g.drawText ("latency " + String (latMs, 1) + " ms", 360, 20, 200, 16, Justification::centredLeft);

    // history: driven input peak (grey), output true peak (green), gain reduction (red, from the top)
    auto ha = historyArea.toFloat();
    const float ceil = proc.state.getRawParameterValue ("ceiling")->load();
    {
    XAZA_SCREEN;
    screenBox (g, ha);
    auto hi = ha.reduced (10.0f, 22.0f);
    const float topDb = 6.0f, botDb = -36.0f;
    auto yOf = [&] (float db) { return jmap (jlimit (botDb, topDb, db), topDb, botDb, hi.getY(), hi.getBottom()); };
    g.setFont (xazaui::uiFont (10.0f));
    for (float db = 0.0f; db >= botDb; db -= 6.0f)
    {
        g.setColour (panelEdge); g.drawHorizontalLine ((int) yOf (db), hi.getX(), hi.getRight());
        g.setColour (dim.withAlpha (0.7f)); g.drawText (String ((int) db), (int) hi.getRight() - 28, (int) yOf (db) - 12, 26, 11, Justification::centredRight);
    }
    const float xStep = hi.getWidth() / (float) (hist.size() - 1);
    Path inPath, outPath;
    inPath.startNewSubPath (hi.getX(), hi.getBottom());
    for (size_t i = 0; i < hist.size(); ++i)
    {
        const float x = hi.getX() + xStep * (float) i;
        inPath.lineTo (x, yOf (hist[i].in));
        if (i == 0) outPath.startNewSubPath (x, yOf (hist[i].out)); else outPath.lineTo (x, yOf (hist[i].out));
    }
    inPath.lineTo (hi.getRight(), hi.getBottom()); inPath.closeSubPath();
    g.setColour (dim.withAlpha (0.25f)); g.fillPath (inPath);
    xazaui::strokeTrace (g, outPath, green, 1.6f);
    // gain reduction bars hang from the top edge: 0..12 dB over the upper 45 % of the display
    const float grH = hi.getHeight() * 0.45f;
    for (size_t i = 0; i < hist.size(); ++i)
    {
        const float d = jlimit (0.0f, 12.0f, -hist[i].gr) / 12.0f;
        if (d <= 0.0f) continue;
        g.setColour (red.withAlpha (0.85f));
        g.fillRect (hi.getX() + xStep * (float) i, ha.getY() + 2.0f, jmax (1.0f, xStep), d * grH);
    }
    g.setColour (warn.withAlpha (0.8f));
    g.drawHorizontalLine ((int) yOf (ceil), hi.getX(), hi.getRight());
    g.setColour (dim); g.setFont (xazaui::uiFont (11.0f));
    xazaui::keyText (g, "IN   *OUT TRUE PEAK*   *GAIN REDUCTION (0..12 dB)*", ha.reduced (10, 4), Justification::bottomLeft, { green, red });
    g.setColour (warn); g.drawText ("ceiling " + String (ceil, 1) + " dBTP", ha.reduced (10, 4).toNearestInt(), Justification::bottomRight);

    // big gain-reduction readout
    g.setColour (text); g.setFont (xazaui::uiFont (22.0f, Font::bold));
    g.drawText (String (gr, 1) + " dB", ha.reduced (12, 26).toNearestInt(), Justification::topLeft);
    g.setColour (dim); g.setFont (xazaui::uiFont (10.0f));
    g.drawText ("GR  (max " + String (grHold, 1) + ")", ha.reduced (12, 52).toNearestInt(), Justification::topLeft);
    }

    // meters
    auto ma = meterArea.toFloat();
    panelBox (g, ma);
    auto row = [&] (int i, const String& name, float value, const String& unit, float norm, Colour c)
    {
        auto r = ma.reduced (10.0f, 6.0f).withHeight (21.0f).translated (0, 22.0f * (float) i);
        g.setColour (dim); g.setFont (xazaui::uiFont (11.0f));
        g.drawText (name, r.withWidth (78.0f), Justification::centredLeft);
        g.setColour (text);
        g.drawText (value <= -119.0f ? String ("-inf") : String (value, 1) + unit, r.removeFromRight (66.0f), Justification::centredRight);
        auto bar = r.withTrimmedLeft (80.0f).reduced (2.0f, 7.0f);
        xazaui::screenFill (g, bar);
        g.setColour (c); g.fillRect (bar.withWidth (bar.getWidth() * jlimit (0.0f, 1.0f, norm)));
    };
    row (0, "IN PEAK", inPeak, " dB", (inPeak + 48.0f) / 54.0f, green);
    row (1, "OUT TP", outTp, " dB", (outTp + 48.0f) / 48.0f, outTp > ceil + 0.01f ? red : green);
    row (2, "GR", gr, " dB", -gr / 12.0f, red);
    row (3, "TP GUARD", guardDb, " dB", -guardDb / 3.0f, warn);
    row (4, "LUFS S", lufsS, "", (lufsS + 40.0f) / 40.0f, green);
}
