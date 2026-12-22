#include "PluginEditor.h"

using namespace juce;


namespace
{
const juce::Colour loColour (xazaui::serA), erColour (xazaui::serB), modColour (xazaui::serC);
}

using namespace juce;

void EchoView::paint (Graphics& g)
{
    using namespace xazaui;
    XAZA_SCREEN;
    const auto all = getLocalBounds().toFloat();
    screenBox (g, all);
    g.setColour (dim); g.setFont (xazaui::uiFont (11.0f, Font::bold));
    g.drawText ("ECHO PATTERN - level of each repeat in the pass band (L up / R down)", all.reduced (12.0f, 8.0f).removeFromTop (16).toNearestInt(), Justification::centredLeft);
    const auto p = all.reduced (12.0f, 8.0f).withTrimmedTop (22.0f).withTrimmedLeft (34.0f).withTrimmedBottom (14.0f);
    xazaui::screenFill (g, p);
    const auto s = proc.settings();
    const double fs = proc.rate();
    const double tL = s.timeMsL, tR = s.mode == xaza::bbd::Mode::Dual ? s.timeMsR : s.timeMsL;
    const double span = jlimit (500.0, 8000.0, std::ceil (jmax (tL, tR) * 8.0 / 250.0) * 250.0);
    auto xOf = [&] (double ms) { return p.getX() + (float) (ms / span) * p.getWidth(); };
    const float cy = p.getCentreY(), hh = p.getHeight() * 0.46f;
    auto hOf = [&] (double db) { return (float) jlimit (0.0, 1.0, (db + 60.0) / 60.0) * hh; };
    g.setFont (xazaui::uiFont (10.0f));
    const double step = span > 4000 ? 1000.0 : span > 1500 ? 500.0 : 100.0;
    for (double ms = 0; ms <= span + 1e-6; ms += step)
    {
        const float x = xOf (ms);
        g.setColour (panelEdge); g.drawVerticalLine ((int) x, p.getY(), p.getBottom());
        g.setColour (dim); g.drawText (ms >= 1000 ? String (ms / 1000, 1) + " s" : String ((int) ms) + " ms", (int) x + 2, (int) p.getBottom(), 60, 14, Justification::centredLeft);
    }
    for (double db : { -20.0, -40.0 })
    {
        g.setColour (panelEdge); g.drawHorizontalLine ((int) (cy - hOf (db)), p.getX(), p.getRight()); g.drawHorizontalLine ((int) (cy + hOf (db)), p.getX(), p.getRight());
        g.setColour (dim); g.drawText (String ((int) db), (int) p.getX() - 32, (int) (cy - hOf (db)) - 7, 28, 14, Justification::centredRight);
    }
    g.setColour (panelEdge.brighter (0.3f)); g.drawHorizontalLine ((int) cy, p.getX(), p.getRight());
    g.setColour (text); g.fillRect (xOf (0) - 1.0f, cy - hh, 2.0f, 2 * hh);
    const double fRef = jmin (1000.0, std::sqrt (jmax (20.0f, s.lowCut) * xaza::bbd::BucketEngine::bandwidthHz (s.stages, s.timeMsL, fs)));
    const double pass = xaza::bbd::BucketEngine::passDb (s, fRef, fs), fbDb = 20 * std::log10 (jmax (1.0e-4f, s.feedback));
    auto bar = [&] (double ms, double db, bool up, Colour c)
    {
        const float x = xOf (ms), h = hOf (db);
        if (x > p.getRight() || h <= 0) return;
        g.setColour (c);
        if (up) g.fillRect (x - 1.5f, cy - h, 3.0f, h); else g.fillRect (x - 1.5f, cy, 3.0f, h);
    };
    for (int k = 1; k < 200; ++k)
    {
        const double db = k * pass + (k - 1) * fbDb;
        if (db < -60) break;
        if (s.mode == xaza::bbd::Mode::PingPong) bar (k * tL, db, k % 2 == 1, k % 2 == 1 ? green : erColour);
        else { bar (k * tL, db, true, green); bar (k * tR, db, false, erColour); }
        if (s.feedback <= 0.0f) break;
    }
    g.setColour (text); g.setFont (xazaui::uiFont (13.0f, Font::bold));
    String t = "at " + String ((int) std::round (fRef)) + " Hz   L " + String (tL, 1) + " ms";
    if (s.mode == xaza::bbd::Mode::Dual) t << "   R " << String (tR, 1) << " ms";
    if (proc.state.getRawParameterValue ("sync")->load() > 0.5f) t << "   (" << String (proc.tempo(), 1) << " BPM)";
    g.drawText (t, p.reduced (10, 6).removeFromTop (18).toNearestInt(), Justification::topRight);
}

void ToneView::paint (Graphics& g)
{
    using namespace xazaui;
    XAZA_SCREEN;
    const auto all = getLocalBounds().toFloat();
    screenBox (g, all);
    g.setColour (dim); g.setFont (xazaui::uiFont (11.0f, Font::bold));
    g.drawText ("REPEAT TONE - repeats 1, 2, 4, 8 (line bandwidth + low cut x feedback)", all.reduced (12.0f, 8.0f).removeFromTop (16).toNearestInt(), Justification::centredLeft);
    const auto p = all.reduced (12.0f, 8.0f).withTrimmedTop (22.0f).withTrimmedLeft (34.0f).withTrimmedBottom (14.0f);
    xazaui::screenFill (g, p);
    const auto s = proc.settings();
    const double fs = proc.rate(), fmax = jmin (20000.0, 0.45 * fs), lmin = std::log (20.0), lmax = std::log (fmax);
    auto xOf = [&] (double hz) { return p.getX() + (float) ((std::log (hz) - lmin) / (lmax - lmin)) * p.getWidth(); };
    auto yOf = [&] (double db) { return p.getY() + (float) jlimit (0.0, 1.0, -db / 60.0) * p.getHeight(); };
    g.setFont (xazaui::uiFont (10.0f));
    for (double hz : { 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0, 20000.0 })
    {
        if (hz > fmax) continue;
        const float x = xOf (hz);
        g.setColour (panelEdge); g.drawVerticalLine ((int) x, p.getY(), p.getBottom());
        g.setColour (dim); g.drawText (hz >= 1000 ? String (hz / 1000, 0) + "k" : String ((int) hz), (int) x - 20, (int) p.getBottom(), 40, 14, Justification::centred);
    }
    for (double db = 0; db >= -60; db -= 12)
    {
        g.setColour (panelEdge); g.drawHorizontalLine ((int) yOf (db), p.getX(), p.getRight());
        g.setColour (dim); g.drawText (String ((int) db), (int) p.getX() - 32, (int) yOf (db) - 7, 28, 14, Justification::centredRight);
    }
    const double fbDb = 20 * std::log10 (jmax (1.0e-4f, s.feedback));
    int i = 0;
    for (int k : { 1, 2, 4, 8 })
    {
        Path path; bool started = false;
        for (float x = p.getX(); x <= p.getRight(); x += 2.0f)
        {
            const double hz = std::exp (lmin + (x - p.getX()) / p.getWidth() * (lmax - lmin));
            const float y = yOf (k * xaza::bbd::BucketEngine::passDb (s, hz, fs) + (k - 1) * fbDb);
            if (! started) { path.startNewSubPath (x, y); started = true; } else path.lineTo (x, y);
        }
        g.setColour (green.withAlpha (1.0f - 0.22f * (float) i++));
        g.strokePath (path, PathStrokeType (k == 1 ? 2.0f : 1.4f));
    }
    const double bw = xaza::bbd::BucketEngine::bandwidthHz (s.stages, s.timeMsL, fs);
    if (bw < fmax) { g.setColour (warn.withAlpha (0.7f)); g.drawVerticalLine ((int) xOf (bw), p.getY(), p.getBottom()); }
    g.setColour (text); g.setFont (xazaui::uiFont (13.0f, Font::bold));
    g.drawText ("line bandwidth " + (bw >= 1000 ? String (bw / 1000, 2) + " kHz" : String ((int) bw) + " Hz"), p.reduced (8, 6).removeFromTop (18).toNearestInt(), Justification::topRight);
}

BucketDelayEditor::BucketDelayEditor (BucketDelayProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);
    content.addAndMakeVisible (visual);
    content.addAndMakeVisible (assist);
    content.addAndMakeVisible (echoView);
    content.addAndMakeVisible (toneView);
    setupChoice (mode, "MODE", "Single: one echo per channel. Dual: separate L and R times. Ping-Pong: mono input, echoes alternate L/R.", "mode");
    setupChoice (stages, "LINE", "Length of the virtual bucket line. The bandwidth is 0.2 x stages / delay time: longer delays get darker, a longer line keeps more highs.", "stages");
    setupChoice (noteL, "NOTE L", "Synced time for L (or all echoes in Single / Ping-Pong).", "noteL");
    setupChoice (noteR, "NOTE R", "Synced time for R (Dual mode).", "noteR");
    sync.setButtonText ("SYNC");
    sync.setTooltip ("On: times follow the host tempo (notes). Off: free times in ms.");
    syncAttachment = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.state, "sync", sync);
    content.addAndMakeVisible (sync);
    setupKnob (timeL, "TIME L", "Free echo time for L (or all echoes in Single / Ping-Pong) when Sync is off.", "timeL", xazaui::green);
    setupKnob (timeR, "TIME R", "Free echo time for R (Dual mode) when Sync is off.", "timeR", erColour);
    setupKnob (feedback, "FEEDBACK", "Level of each repeat relative to the previous one (mid frequencies). Above 100 % the repeats grow until the drive curve holds them.", "feedback", loColour);
    setupKnob (lowCut, "LOW CUT", "High-pass inside the loop: each repeat gets thinner.", "lowCut", loColour);
    setupKnob (drive, "DRIVE", "Saturation inside the loop (0 = linear). Small signals keep their level; loud repeats compress.", "drive", loColour);
    setupKnob (modRate, "MOD RATE", "Speed of the delay modulation (sine, L and R in quadrature).", "modRate", modColour);
    setupKnob (modDepth, "MOD DEPTH", "Peak pitch deviation of the echoes in cents (chorus-like at higher values).", "modDepth", modColour);
    setupKnob (width, "WIDTH", "Stereo width of the echoes (0 % = mono).", "width", modColour);
    setupKnob (mix, "MIX", "Dry/wet balance. 0 % = input unchanged.", "mix", xazaui::green);
    setupKnob (output, "OUTPUT", "Output level.", "output", xazaui::dim);
    int id = 1;
    for (const auto& fp : BucketDelayProcessor::factoryPresets()) presets.addItem (fp.name, id++);
    presets.setTextWhenNothingSelected ("Factory presets");
    presets.onChange = [this] { proc.applyFactoryPreset (presets.getSelectedId() - 1); };
    content.addAndMakeVisible (presets);
    content.sendLookAndFeelChange();   // value boxes are created before the skin is known
    setResizable (true, true);
    setResizeLimits (fullW * 6 / 10, fullH * 6 / 10, fullW * 2, fullH * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) fullW / fullH);
    setSize (fullW, fullH);
    startTimerHz (20);
}

BucketDelayEditor::~BucketDelayEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void BucketDelayEditor::setupKnob (Knob& k, const char* name, const char* tip, const String& paramId, Colour c)
{
    k.slider.setTextBoxStyle (Slider::TextBoxBelow, false, 74, 18);
    k.slider.setTooltip (tip);
    k.slider.setColour (Slider::rotarySliderFillColourId, c);
    k.label.setText (name, dontSendNotification);
    k.label.setJustificationType (Justification::centred);
    k.label.setFont (xazaui::uiFont (11.0f, Font::bold));
    k.attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.state, paramId, k.slider);
    content.addAndMakeVisible (k.slider);
    content.addAndMakeVisible (k.label);
}

void BucketDelayEditor::setupChoice (Choice& c, const char* name, const char* tip, const String& paramId)
{
    if (auto* prm = dynamic_cast<AudioParameterChoice*> (proc.state.getParameter (paramId))) c.box.addItemList (prm->choices, 1);
    c.box.setTooltip (tip);
    c.attachment = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (proc.state, paramId, c.box);
    c.label.setText (name, dontSendNotification);
    c.label.setFont (xazaui::uiFont (11.0f, Font::bold));
    c.label.setJustificationType (Justification::centredLeft);
    content.addAndMakeVisible (c.box);
    content.addAndMakeVisible (c.label);
}

void BucketDelayEditor::resized()
{
    content.setBounds (0, 0, fullW, fullH);
    assist.setBounds ({});   // not part of the arrangement
    content.setTransform (AffineTransform::scale ((float) getWidth() / fullW, (float) getHeight() / fullH));
    auto header = Rectangle<int> (0, 0, designW, 56).reduced (16, 12);
    presets.setBounds (header.removeFromRight (200));
    header.removeFromRight (20);
    stages.box.setBounds (header.removeFromRight (130)); stages.label.setBounds (header.removeFromRight (46));
    header.removeFromRight (16);
    mode.box.setBounds (header.removeFromRight (120)); mode.label.setBounds (header.removeFromRight (46));
    auto body = Rectangle<int> (0, 56, designW, designH - 56).reduced (16, 10);
    auto bottom = body.removeFromBottom (220);
    body.removeFromBottom (8);
    echoView.setBounds (body.removeFromLeft (body.getWidth() * 55 / 100));
    body.removeFromLeft (10);
    toneView.setBounds (body);
    timeArea = bottom.removeFromLeft (300); bottom.removeFromLeft (10);
    loopArea = bottom.removeFromLeft (330); bottom.removeFromLeft (10);
    motionArea = bottom.removeFromLeft (330); bottom.removeFromLeft (10);
    outArea = bottom;
    auto place = [] (Knob& k, Rectangle<int> r) { r = r.reduced (2, 0); k.label.setBounds (r.removeFromTop (14)); k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, juce::jmin (74, r.getWidth()), 18); k.slider.setBounds (r); };
    auto row = [&] (Rectangle<int> a, std::initializer_list<Knob*> ks, int skip)
    {
        a = a.reduced (8, 8); a.removeFromTop (24 + skip); a = a.removeFromTop (150 - skip);
        const int w = a.getWidth() / (int) ks.size();
        for (auto* k : ks) place (*k, a.removeFromLeft (w));
    };
    {
        auto a = timeArea.reduced (8, 8); a.removeFromTop (24);
        auto r1 = a.removeFromTop (24);
        sync.setBounds (r1.removeFromLeft (70)); r1.removeFromLeft (6);
        noteL.label.setBounds (0, 0, 0, 0); noteR.label.setBounds (0, 0, 0, 0);
        noteL.box.setBounds (r1.removeFromLeft (r1.getWidth() / 2 - 3)); r1.removeFromLeft (6); noteR.box.setBounds (r1);
    }
    row (timeArea, { &timeL, &timeR }, 32);
    row (loopArea, { &feedback, &lowCut, &drive }, 0);
    row (motionArea, { &modRate, &modDepth, &width }, 0);
    row (outArea, { &mix, &output }, 0);
    visual.place (content, Rectangle<int> (0, 56, designW, designH - 56).reduced (16, 10), { &timeArea, &loopArea, &motionArea, &outArea });
    assist.place (16, fullH - assist.height, fullW - 32);
}

void BucketDelayEditor::timerCallback()
{
    echoView.repaint();
    toneView.repaint();
    const bool synced = sync.getToggleState();
    timeL.slider.setEnabled (! synced); timeR.slider.setEnabled (! synced);
    noteL.box.setEnabled (synced); noteR.box.setEnabled (synced);
    repaint (outArea.transformedBy (content.getTransform()));
}

void BucketDelayEditor::paint (Graphics& g)
{
    using namespace xazaui;
    g.addTransform (content.getTransform());
    lnf.paintFace (g, content, fullW, fullH);
    const std::pair<Rectangle<int>, const char*> groups[] = { { timeArea, "TIME" }, { loopArea, "FEEDBACK LOOP" }, { motionArea, "MOTION / IMAGE" }, { outArea, "OUTPUT" } };
    int i = 0;
    for (const auto& [a, name] : groups)
    {
        panelBox (g, a, name, i);
        ++i;
    }
    g.setColour (dim); g.setFont (xazaui::uiFont (11.0f));
    g.drawText ("Latency 0  |  out " + String (proc.wetLevelDb(), 1) + " dBFS", outArea.reduced (10, 8).removeFromBottom (16), Justification::centredLeft);
}
