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

namespace
{
void grid (Graphics& g, Rectangle<float> r) { g.setColour (xazaui::background); g.fillRect (r); }
void bar (Graphics& g, Rectangle<float> r, float frac, Colour c, const String& label, const String& value)
{
    using namespace xazaui;
    g.setColour (dim); g.setFont (FontOptions (10.0f)); g.drawText (label, r.removeFromTop (14), Justification::centredLeft);
    auto v = r.removeFromBottom (16);
    g.setColour (panelEdge); g.fillRect (r);
    g.setColour (c); g.fillRect (r.withWidth (r.getWidth() * jlimit (0.0f, 1.0f, frac)));
    g.setColour (text); g.setFont (FontOptions (12.0f, Font::bold)); g.drawText (value, v, Justification::centredLeft);
}
}

void ModuleView::paint (Graphics& g)
{
    using namespace xazaui;
    auto r = getLocalBounds().toFloat();
    grid (g, r);
    r = r.reduced (8, 8);
    const auto p = proc.readParams();
    const double fs = proc.getSampleRate() > 0 ? proc.getSampleRate() : 48000.0;
    auto& m = proc.engine.meters;
    g.setFont (FontOptions (10.0f));
    if (module == xaza::msu::Eq)
    {
        auto pr = r.withTrimmedBottom (12);
        auto xf = [&] (double f) { return pr.getX() + (float) (std::log (f / 20.0) / std::log (1000.0)) * pr.getWidth(); };
        auto yd = [&] (double db) { return jmap ((float) jlimit (-12.0, 12.0, db), -12.0f, 12.0f, pr.getBottom(), pr.getY()); };
        for (double f : { 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0 })
        {
            g.setColour (panelEdge.withAlpha (0.6f)); g.drawVerticalLine ((int) xf (f), pr.getY(), pr.getBottom());
            g.setColour (dim); g.drawText (f >= 1000.0 ? String (roundToInt (f / 1000.0)) + "k" : String (roundToInt (f)), (int) xf (f) - 15, (int) pr.getBottom() + 1, 30, 10, Justification::centred);
        }
        for (int db : { -12, -6, 0, 6, 12 })
        {
            g.setColour (db == 0 ? dim.withAlpha (0.6f) : panelEdge.withAlpha (0.6f)); g.drawHorizontalLine ((int) yd (db), pr.getX(), pr.getRight());
            g.setColour (dim); g.drawText ((db > 0 ? "+" : "") + String (db), (int) pr.getRight() - 26, (int) yd (db) + (db == 12 ? 1 : -10), 24, 10, Justification::centredRight);
        }
        Path path;
        for (int i = 0; i <= 240; ++i)
        {
            const double f = 20.0 * std::pow (1000.0, i / 240.0);
            const float x = xf (f), y = yd (xaza::tne::curveDb (p.eq, fs, std::min (f, 0.49 * fs)));
            if (i == 0) path.startNewSubPath (x, y); else path.lineTo (x, y);
        }
        g.setColour (green); g.strokePath (path, PathStrokeType (2.0f));
        g.setColour (dim); g.drawText ("EQ curve (006 engine)" + String (p.eq.autoGain ? ", before auto gain" : ""), (int) pr.getX() + 6, (int) pr.getY() + 2, 300, 12, Justification::centredLeft);
    }
    else if (module == xaza::msu::Dyn)
    {
        auto sq = r.withWidth (r.getHeight()).withX (r.getX() + 10);
        auto mp = [&] (double inDb, double outDb) { return Point<float> (jmap ((float) inDb, -60.0f, 0.0f, sq.getX(), sq.getRight()), jmap ((float) jlimit (-60.0, 0.0, outDb), -60.0f, 0.0f, sq.getBottom(), sq.getY())); };
        g.setColour (panelEdge); g.drawRect (sq);
        for (int db : { -48, -36, -24, -12 }) { g.drawLine ({ mp (db, -60), mp (db, 0) }, 0.5f); g.drawLine ({ mp (-60, db), mp (0, db) }, 0.5f); }
        g.setColour (dim.withAlpha (0.6f)); g.drawLine ({ mp (-60, -60), mp (0, 0) }, 1.0f);
        Path c;
        for (int i = 0; i <= 120; ++i) { const double in = -60.0 + i * 0.5; const auto pt = mp (in, in + xaza::tcomp::staticGainDb (in, p.dyn)); if (i == 0) c.startNewSubPath (pt); else c.lineTo (pt); }
        g.setColour (green); g.strokePath (c, PathStrokeType (2.0f));
        auto t = r.withTrimmedLeft (sq.getWidth() + 40).withWidth (260);
        bar (g, t.removeFromTop (56), -m.dynGrDb.load() / 12.0f, warn, "GAIN REDUCTION", String (m.dynGrDb.load(), 1) + " dB");
        g.setColour (dim); g.drawText ("static curve (011 engine), RMS detector", t.removeFromTop (16), Justification::centredLeft);
    }
    else if (module == xaza::msu::Multi)
    {
        const char* nm[] = { "LOW", "MID", "HIGH" };
        auto t = r.withWidth (360);
        for (int b = 0; b < 3; ++b) bar (g, t.removeFromTop (56), -m.multiGrDb[(size_t) b].load() / 12.0f, warn, String (nm[b]) + " GAIN REDUCTION", String (m.multiGrDb[(size_t) b].load(), 1) + " dB");
        g.setColour (dim);
        g.drawText ("3 bands LR4 (025 engine): " + String (roundToInt (p.multi.crossoverHz[0])) + " Hz / " + String (roundToInt (p.multi.crossoverHz[1])) + " Hz", r.withTrimmedLeft (400).removeFromTop (16), Justification::centredLeft);
    }
    else if (module == xaza::msu::Sat)
    {
        auto t = r.withWidth (360);
        const float c = m.satColourDb.load();
        bar (g, t.removeFromTop (56), (c + 60.0f) / 60.0f, green, "ADDED HARMONICS (PEAK)", c <= -119.0f ? String ("-inf") : String (c, 1) + " dBFS");
        g.setColour (dim); g.drawText ("even and odd generators in parallel, 8x + ADAA (032 engine), latency " + String (proc.engine.moduleLatency (xaza::msu::Sat)) + " samples", t.removeFromTop (16), Justification::centredLeft);
    }
    else if (module == xaza::msu::Image)
    {
        const char* nm[] = { "LOW", "LOW-MID", "HIGH-MID", "HIGH" };
        auto t = r.withWidth (360);
        for (int b = 0; b < 4; ++b) bar (g, t.removeFromTop (44), (float) p.image.width[(size_t) b] / 2.0f, green, String (nm[b]) + " WIDTH", String (roundToInt (p.image.width[(size_t) b] * 100.0)) + " %");
        g.setColour (dim); g.drawText ("side level per band, mono sum unchanged (056 engine)", r.withTrimmedLeft (400).removeFromTop (16), Justification::centredLeft);
    }
    else if (module == xaza::msu::Limit)
    {
        auto t = r.withWidth (360);
        bar (g, t.removeFromTop (56), -m.limGrDb.load() / 12.0f, warn, "GAIN REDUCTION", String (m.limGrDb.load(), 1) + " dB");
        g.setColour (dim); g.drawText ("true-peak limiter (045 engine), ceiling " + String (p.limit.ceilingDb, 1) + " dBTP, latency " + String (proc.engine.moduleLatency (xaza::msu::Limit)) + " samples", t.removeFromTop (16), Justification::centredLeft);
    }
    if (! xaza::msu::isActive (p, module))
    {
        g.setColour (warn); g.setFont (FontOptions (12.0f, Font::bold));
        g.drawText (xaza::msu::isPlaced (p, module) ? "MODULE OFF" : "NOT IN THE CHAIN", getLocalBounds().reduced (10), Justification::topRight);
    }
}

void OutputMeter::paint (Graphics& g)
{
    using namespace xazaui;
    auto r = getLocalBounds().toFloat();
    grid (g, r);
    auto t = r.reduced (10, 6);
    auto& rd = proc.engine.loudness.readings;
    auto fmt = [] (float v, const char* u) { return v <= -69.0f ? String ("-inf") : String (v, 1) + " " + u; };
    auto line = [&] (const String& a, const String& b, Colour c)
    {
        auto row = t.removeFromTop (34);
        g.setColour (dim); g.setFont (FontOptions (10.0f)); g.drawText (a, row.removeFromTop (14), Justification::centredLeft);
        g.setColour (c); g.setFont (FontOptions (15.0f, Font::bold)); g.drawText (b, row, Justification::centredLeft);
    };
    line ("SHORT-TERM", fmt (rd.shortTerm.load(), "LUFS"), green);
    line ("INTEGRATED", fmt (rd.integrated.load(), "LUFS"), text);
    line ("MOMENTARY", fmt (rd.momentary.load(), "LUFS"), text);
    line ("TRUE PEAK", fmt (rd.truePeakDb.load(), "dBTP"), rd.truePeakDb.load() > -1.0f ? warn : text);
    line ("LRA", String (rd.range.load(), 1) + " LU", text);
    line ("LATENCY", String (proc.engine.latency()) + " samples", dim);
}

MasterSuiteEditor::MasterSuiteEditor (MasterSuiteProcessor& p) : AudioProcessorEditor (p), proc (p), view (p), meter (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);
    content.addAndMakeVisible (view);
    content.addAndMakeVisible (meter);

    preset.setTextWhenNothingSelected ("Presets");
    int id = 1; for (const auto& f : MasterSuiteProcessor::factoryPresets()) preset.addItem (f.name, id++);
    preset.onChange = [this] { proc.applyFactoryPreset (preset.getSelectedId() - 1); };
    content.addAndMakeVisible (preset);

    const StringArray mods { "-", "EQ", "DYNAMICS", "MULTIBAND", "SATURATE", "IMAGE", "LIMIT" };
    for (int k = 0; k < 6; ++k)
    {
        slots[(size_t) k].addItemList (mods, 1);
        slots[(size_t) k].setTooltip ("Module in slot " + String (k + 1) + ". The signal flows left to right; a module placed twice counts once.");
        slotAtt[(size_t) k] = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (proc.state, "slot" + String (k + 1), slots[(size_t) k]);
        content.addAndMakeVisible (slots[(size_t) k]);
    }
    const char* onIds[] = { "eq_on", "dyn_on", "mb_on", "sat_on", "img_on", "lim_on" };
    for (int m = 0; m < 6; ++m)
    {
        auto& t = tabs[(size_t) m];
        t.setButtonText (mods[m + 1]);
        t.setClickingTogglesState (false);
        t.setColour (TextButton::buttonColourId, xazaui::panel);
        t.setColour (TextButton::buttonOnColourId, xazaui::greenDim);
        t.setColour (TextButton::textColourOffId, xazaui::dim);
        t.setColour (TextButton::textColourOnId, xazaui::text);
        t.onClick = [this, m] { selectModule (m + 1); };
        content.addAndMakeVisible (t);
        auto& o = onButtons[(size_t) m];
        o.setButtonText ("ON");
        o.setTooltip ("Switch this module on or off (20 ms crossfade; the latency stays the same).");
        onAtt[(size_t) m] = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.state, onIds[m], o);
        content.addAndMakeVisible (o);
    }
    eqAutoAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.state, "eq_auto", eqAuto);
    eqAuto.setTooltip ("EQ level compensation for pink noise (006 engine).");
    content.addAndMakeVisible (eqAuto);

    struct K { const char* id; const char* name; int module; };
    const K list[] = {
        { "eq_lo_g", "LOW", 1 }, { "eq_lo_f", "FREQ", 1 }, { "eq_lm_g", "LOW-MID", 1 }, { "eq_lm_f", "FREQ", 1 },
        { "eq_hm_g", "HIGH-MID", 1 }, { "eq_hm_f", "FREQ", 1 }, { "eq_hi_g", "HIGH", 1 }, { "eq_hi_f", "FREQ", 1 },
        { "dyn_thr", "THRESHOLD", 2 }, { "dyn_ratio", "RATIO", 2 }, { "dyn_att", "ATTACK", 2 }, { "dyn_rel", "RELEASE", 2 },
        { "dyn_auto", "AUTO REL.", 2 }, { "dyn_makeup", "MAKEUP", 2 }, { "dyn_mix", "MIX", 2 },
        { "mb_x1", "LOW / MID", 3 }, { "mb_x2", "MID / HIGH", 3 }, { "mb_thr1", "LOW THR.", 3 }, { "mb_thr2", "MID THR.", 3 },
        { "mb_thr3", "HIGH THR.", 3 }, { "mb_ratio", "RATIO", 3 }, { "mb_att", "ATTACK", 3 }, { "mb_rel", "RELEASE", 3 },
        { "sat_even", "EVEN DRIVE", 4 }, { "sat_evenmix", "EVEN AMOUNT", 4 }, { "sat_odd", "ODD DRIVE", 4 }, { "sat_oddmix", "ODD AMOUNT", 4 },
        { "img_w1", "LOW", 5 }, { "img_w2", "LOW-MID", 5 }, { "img_w3", "HIGH-MID", 5 }, { "img_w4", "HIGH", 5 },
        { "lim_in", "INPUT", 6 }, { "lim_ceil", "CEILING", 6 }, { "lim_rel", "RELEASE", 6 }, { "lim_adapt", "ADAPTIVE", 6 } };
    for (const auto& k : list)
    {
        auto kn = std::make_unique<Knob>();
        kn->name = k.name; kn->module = k.module;
        kn->s.setTextBoxStyle (Slider::TextBoxBelow, false, 84, 18);
        if (auto* prm = proc.state.getParameter (k.id)) kn->s.setTooltip (prm->getName (64));
        kn->att = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.state, k.id, kn->s);
        content.addChildComponent (kn->s);
        knobs.push_back (std::move (kn));
    }
    outKnob = std::make_unique<Knob>();
    outKnob->name = "OUTPUT";
    outKnob->s.setTextBoxStyle (Slider::TextBoxBelow, false, 84, 18);
    outKnob->att = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.state, "output", outKnob->s);
    content.addAndMakeVisible (outKnob->s);

    setResizable (true, true);
    setResizeLimits (designW * 6 / 10, designH * 6 / 10, designW * 2, designH * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) designW / designH);
    setSize (designW, designH);
    selectModule (1);
    startTimerHz (30);
}

MasterSuiteEditor::~MasterSuiteEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void MasterSuiteEditor::selectModule (int m)
{
    selected = jlimit (1, 6, m);
    view.module = selected;
    for (int k = 0; k < 6; ++k) { tabs[(size_t) k].setToggleState (k + 1 == selected, dontSendNotification); onButtons[(size_t) k].setVisible (k + 1 == selected); }
    for (auto& k : knobs) k->s.setVisible (k->module == selected);
    eqAuto.setVisible (selected == 1);
    resized();
    repaint();
}

void MasterSuiteEditor::resized()
{
    content.setBounds (0, 0, designW, designH);
    content.setTransform (AffineTransform::scale ((float) getWidth() / designW, (float) getHeight() / designH));
    auto header = Rectangle<int> (0, 0, designW, 56).reduced (16, 14);
    preset.setBounds (header.removeFromRight (220));

    auto body = Rectangle<int> (0, 56, designW, designH - 56).reduced (16, 12);
    chainBox = body.removeFromTop (92); body.removeFromTop (12);
    {
        auto r = chainBox.reduced (12).withTrimmedTop (22);
        const int w = (r.getWidth() - 5 * 34) / 6;
        for (int k = 0; k < 6; ++k) { slots[(size_t) k].setBounds (r.removeFromLeft (w).withSizeKeepingCentre (w, 30)); r.removeFromLeft (34); }
    }
    meterBox = body.removeFromRight (250); body.removeFromRight (12);
    moduleBox = body;
    {
        auto m = meterBox.reduced (10).withTrimmedTop (22);
        outKnob->s.setBounds (m.removeFromBottom (130).withSizeKeepingCentre (110, 114));
        m.removeFromBottom (24);
        meter.setBounds (m);
    }
    auto r = moduleBox.reduced (12).withTrimmedTop (22);
    auto tabRow = r.removeFromTop (32);
    const int tw = tabRow.getWidth() / 6;
    for (int k = 0; k < 6; ++k) tabs[(size_t) k].setBounds (tabRow.removeFromLeft (tw).reduced (3, 0));
    r.removeFromTop (10);
    auto top = r.removeFromTop (28);
    onButtons[(size_t) selected - 1].setBounds (top.removeFromLeft (64));
    top.removeFromLeft (8);
    eqAuto.setBounds (top.removeFromLeft (104));
    r.removeFromTop (6);
    view.setBounds (r.removeFromTop (190));
    r.removeFromTop (8);
    std::vector<Knob*> vis; for (auto& k : knobs) if (k->module == selected) vis.push_back (k.get());
    const int perRow = 8, kw = r.getWidth() / perRow;
    for (size_t i = 0; i < vis.size(); ++i)
    {
        auto c = Rectangle<int> (r.getX() + (int) (i % perRow) * kw, r.getY(), kw, r.getHeight()).reduced (4, 4);
        c.removeFromTop (18);
        vis[i]->s.setBounds (c.withSizeKeepingCentre (jmin (c.getWidth(), 110), jmin (c.getHeight(), 120)));
    }
}

void MasterSuiteEditor::timerCallback()
{
    auto fall = [] (float c, float v) { return v >= c ? v : jmax (v, c - 1.5f); };
    inPk = fall (inPk, proc.engine.meters.inPeakDb.load());
    outPk = fall (outPk, proc.engine.meters.outPeakDb.load());
    view.repaint(); meter.repaint();
    repaint();
}

void MasterSuiteEditor::paint (Graphics& g)
{
    using namespace xazaui;
    g.fillAll (background);
    g.addTransform (content.getTransform());
    g.setColour (text); g.setFont (FontOptions (19.0f, Font::bold));
    g.drawText ("XAZA MASTER SUITE", 16, 8, 320, 24, Justification::centredLeft);
    g.setColour (green); g.setFont (FontOptions (10.0f));
    g.drawText ("XAZAINSPAIN AUDIO TECHNOLOGIES", 16, 30, 300, 14, Justification::centredLeft);
    g.setColour (dim); g.setFont (FontOptions (11.0f));
    g.drawText ("modular mastering chain  |  latency " + String (proc.engine.latency()) + " samples (constant)", 300, 12, 420, 14, Justification::centredLeft);
    auto pk = [] (float v) { return v <= -119.0f ? String ("-inf") : String (v, 1); };
    g.drawText ("IN " + pk (inPk) + "   OUT " + pk (outPk) + " dBFS", 300, 28, 300, 14, Justification::centredLeft);
    g.setColour (panelEdge); g.drawHorizontalLine (56, 0.0f, (float) designW);

    auto box = [&] (Rectangle<int> a, const String& title)
    {
        g.setColour (panel); g.fillRoundedRectangle (a.toFloat(), 4.0f);
        g.setColour (panelEdge); g.drawRoundedRectangle (a.toFloat(), 4.0f, 1.0f);
        g.setColour (dim); g.setFont (FontOptions (12.0f, Font::bold));
        g.drawText (title, a.reduced (12, 6).removeFromTop (16), Justification::centredLeft);
    };
    box (chainBox, "CHAIN  (input -> output)");
    box (moduleBox, "MODULE");
    box (meterBox, "OUTPUT");
    const auto p = proc.readParams();
    for (int k = 0; k < 6; ++k)
    {
        const auto b = slots[(size_t) k].getBounds();
        if (k < 5) { g.setColour (dim); g.setFont (FontOptions (16.0f, Font::bold)); g.drawText (">", b.getRight(), b.getY(), 34, b.getHeight(), Justification::centred); }
        const int m = p.slots[(size_t) k];
        bool dup = false; for (int j = 0; j < k; ++j) dup = dup || (p.slots[(size_t) j] == m && m != 0);
        const float a = m >= 1 && ! dup ? proc.engine.meters.moduleMix[(size_t) m].load() : 0.0f;
        g.setColour (m == 0 ? panelEdge : (dup ? warn : (a > 0.5f ? green : panelEdge)));
        g.fillRoundedRectangle (Rectangle<float> ((float) b.getX(), (float) b.getBottom() + 4, (float) b.getWidth(), 4.0f), 2.0f);
        if (dup) { g.setColour (warn); g.setFont (FontOptions (9.0f)); g.drawText ("duplicate: ignored", b.translated (0, 12), Justification::centredBottom); }
    }
    for (auto& k : knobs)
        if (k->s.isVisible())
        {
            g.setColour (text); g.setFont (FontOptions (11.5f, Font::bold));
            g.drawText (k->name, k->s.getBounds().withHeight (16).translated (0, -18).expanded (14, 0), Justification::centred);
        }
    g.setColour (text); g.setFont (FontOptions (11.5f, Font::bold));
    g.drawText (outKnob->name, outKnob->s.getBounds().withHeight (16).translated (0, -18).expanded (14, 0), Justification::centred);
}
