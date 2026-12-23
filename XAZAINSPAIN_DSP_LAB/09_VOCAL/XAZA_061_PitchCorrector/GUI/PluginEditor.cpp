#include "PluginEditor.h"

using namespace juce;

namespace
{
using namespace xaza::ptc;
const Colour inColour (xazaui::serDim), targetColour (xazaui::serA), vibColour (xazaui::serB), harmonyColour (xazaui::serC);

String noteName (float midi)
{
    if (midi < 0.0f) return "--";
    const int n = (int) std::lround (midi);
    return PitchCorrectorProcessor::noteNames()[n % 12] + String (n / 12 - 1);
}
bool inMask (uint16_t mask, int midi) { return ((mask >> (((midi % 12) + 12) % 12)) & 1) != 0; }
bool singing (const DisplayFrame& f) { return f.voiced && f.inMidi >= 0.0f; }
}

// ---- pitch history -----------------------------------------------------------------------------
void PitchView::push (const DisplayFrame& f)
{
    hist[(size_t) pos] = f;
    pos = (pos + 1) % histLen;
    last = f;
}

void PitchView::paint (Graphics& g)
{
    using namespace xazaui;
    XAZA_SCREEN;
    const auto all = getLocalBounds().toFloat();
    screenBox (g, all);
    auto area = all.reduced (12.0f, 8.0f);
    const auto title = area.removeFromTop (18.0f);
    g.setFont (uiFont (12.0f, Font::bold));
    keyText (g, "*SUNG*     *CORRECTED*     *TARGET NOTE*     *HARMONY*", title, Justification::centredRight, { inColour, green, targetColour, harmonyColour });
    g.setColour (dim);
    g.drawText ("LAST 4 SECONDS", title, Justification::centredLeft);
    auto plot = area.withTrimmedLeft (38.0f).withTrimmedTop (4.0f);
    screenFill (g, plot);

    // follow the voice: keep the whole phrase in view, move slowly
    float lo = 1000.0f, hi = -1000.0f;
    for (const auto& f : hist) if (singing (f))
    {
        lo = jmin (lo, f.outMidi); hi = jmax (hi, f.outMidi);
        for (float h : f.harmony) if (h >= 0.0f) { lo = jmin (lo, h); hi = jmax (hi, h); }
    }
    if (hi >= lo)
    {
        centre += 0.12f * (0.5f * (lo + hi) - centre);
        span += 0.12f * (jlimit (12.0f, 36.0f, hi - lo + 5.0f) - span);
    }
    const float row = plot.getHeight() / span;
    auto y = [&] (float m) { return plot.getCentreY() - (m - centre) * row; };
    const auto mask = proc.currentMask();
    const int first = (int) std::floor (centre - span / 2) - 1, lastRow = (int) std::ceil (centre + span / 2) + 1;
    g.setFont (uiFont (jlimit (9.0f, 12.5f, row * 0.8f), Font::bold));
    for (int m = first; m <= lastRow; ++m)
    {
        const auto r = Rectangle<float> (plot.getX(), y ((float) m) - row * 0.5f, plot.getWidth(), row).getIntersection (plot);
        if (r.isEmpty()) continue;
        const bool on = inMask (mask, m);
        if (on) { g.setColour (text.withAlpha (0.05f)); g.fillRect (r.reduced (0.0f, 0.5f)); }
        if (m % 12 == 0) { g.setColour (panelEdge.brighter (0.2f)); g.fillRect (plot.getX(), r.getBottom() - 0.5f, plot.getWidth(), 1.0f); }
        if (y ((float) m) > plot.getY() + 5.0f && y ((float) m) < plot.getBottom() - 5.0f && (on || row > 13.0f))
        {
            g.setColour (on ? text : dim.withAlpha (0.45f));
            g.drawText (noteName ((float) m), Rectangle<float> (plot.getX() - 40.0f, y ((float) m) - 7.0f, 34.0f, 14.0f), Justification::centredRight);
        }
    }

    const Graphics::ScopedSaveState clip (g);
    g.reduceClipRegion (plot.toNearestInt());
    auto x = [&] (int i) { return plot.getX() + plot.getWidth() * (float) i / (float) (histLen - 1); };
    auto at = [&] (int i) -> const DisplayFrame& { return hist[(size_t) ((pos + i) % histLen)]; };

    // target notes: one block per held note
    for (int i = 0; i < histLen;)
    {
        const auto& f = at (i);
        int e = i + 1;
        while (e < histLen && at (e).target == f.target && at (e).voiced == f.voiced) ++e;
        if (singing (f) && f.target >= 0.0f)
        {
            const auto r = Rectangle<float> (x (i), y (f.target) - row * 0.42f, jmax (2.0f, x (jmin (e, histLen - 1)) - x (i)), row * 0.84f);
            g.setColour (targetColour.withAlpha (0.22f)); g.fillRoundedRectangle (r, 4.0f);
            g.setColour (targetColour.withAlpha (0.65f)); g.drawRoundedRectangle (r.reduced (0.6f), 4.0f, 1.2f);
        }
        i = e;
    }
    auto trace = [&] (auto value)
    {
        Path p;
        bool open = false; float before = 0.0f;
        for (int i = 0; i < histLen; i += 2)
        {
            const auto& f = at (i);
            const float v = value (f);
            if (! singing (f) || v < 0.0f) { open = false; continue; }
            if (open && std::abs (v - before) < 3.0f) p.lineTo (x (i), y (v)); else p.startNewSubPath (x (i), y (v));
            open = true; before = v;
        }
        return p;
    };
    g.setColour (harmonyColour);
    for (size_t k = 0; k < (size_t) maxHarmonies; ++k) g.strokePath (trace ([k] (const DisplayFrame& f) { return f.harmony[k]; }), PathStrokeType (1.8f));
    g.setColour (inColour); g.strokePath (trace ([] (const DisplayFrame& f) { return f.inMidi; }), PathStrokeType (1.5f));
    strokeTrace (g, trace ([] (const DisplayFrame& f) { return f.outMidi; }), green, 2.4f);
}

// ---- chromatic circle --------------------------------------------------------------------------
void NoteWheel::paint (Graphics& g)
{
    using namespace xazaui;
    XAZA_SCREEN;
    screenBox (g, getLocalBounds().toFloat());
    const auto c = getLocalBounds().toFloat().getCentre();
    const float R = radius() - 6.0f, step = MathConstants<float>::twoPi / 12.0f;
    const auto mask = proc.currentMask();
    const bool on = singing (frame);
    const int target = on && frame.target >= 0.0f ? (int) std::lround (frame.target) % 12 : -1;
    for (int i = 0; i < 12; ++i)
    {
        const float a = step * (float) i;
        Path p;
        p.addPieSegment (disc (c, R), a - step * 0.5f + 0.025f, a + step * 0.5f - 0.025f, 0.74f);
        const bool lit = inMask (mask, i), hit = i == target;
        g.setColour (hit ? targetColour : lit ? green.withAlpha (0.42f) : text.withAlpha (0.06f));
        g.fillPath (p);
        g.setColour (hit ? inkOn (targetColour) : lit ? text : dim.withAlpha (0.7f));
        g.setFont (uiFont (14.0f, Font::bold));
        g.drawText (PitchCorrectorProcessor::noteNames()[i], Rectangle<float> (34, 18).withCentre (c.getPointOnCircumference (R * 0.87f, a)), Justification::centred);
    }
    const float rail = R * 0.66f;
    g.setColour (text.withAlpha (0.12f)); g.drawEllipse (disc (c, rail), 1.0f);
    if (on)
    {
        auto angle = [&] (float m) { return step * std::fmod (m, 12.0f); };
        const float a0 = angle (frame.inMidi), move = jlimit (-6.0f, 6.0f, frame.outMidi - frame.inMidi) * step;
        Path arc; arc.addCentredArc (c.x, c.y, rail, rail, 0.0f, a0, a0 + move, true);
        g.setColour (green.withAlpha (0.8f)); g.strokePath (arc, PathStrokeType (4.0f, PathStrokeType::curved, PathStrokeType::rounded));
        g.setColour (inColour); g.drawLine ({ c.getPointOnCircumference (rail * 0.80f, a0), c.getPointOnCircumference (rail * 1.08f, a0) }, 2.5f);
        g.setColour (green); g.fillEllipse (disc (c.getPointOnCircumference (rail, a0 + move), 7.0f));
    }
    auto line = [&] (const String& s, float dy, float size, Colour col)
    {
        g.setColour (col); g.setFont (uiFont (size, Font::bold));
        g.drawText (s, Rectangle<float> (R * 1.1f, size + 4.0f).withCentre (c.translated (0.0f, dy)), Justification::centred);
    };
    line (on ? noteName (frame.target >= 0.0f ? frame.target : frame.inMidi) : String ("--"), -10.0f, 44.0f, on ? targetColour : dim);
    if (on && frame.target >= 0.0f)
    {
        const int off = roundToInt ((frame.inMidi - frame.target) * 100.0f);
        line ("sung " + String (off > 0 ? "+" : "") + String (off) + " ct", 22.0f, 13.0f, text);
    }
    else line (on ? "no target" : "no voice", 22.0f, 13.0f, dim);
}

void NoteWheel::mouseDown (const MouseEvent& e)
{
    const auto c = getLocalBounds().toFloat().getCentre();
    const float d = c.getDistanceFrom (e.position), R = radius();
    if (d < R * 0.68f || d > R) return;
    const int i = (roundToInt (c.getAngleToPoint (e.position) / (MathConstants<float>::twoPi / 12.0f)) % 12 + 12) % 12;
    const auto mask = proc.currentMask();
    auto set = [this] (const String& id, float v)
    {
        if (auto* p = proc.state.getParameter (id)) { p->beginChangeGesture(); p->setValueNotifyingHost (p->convertTo0to1 (v)); p->endChangeGesture(); }
    };
    for (int k = 0; k < 12; ++k) set ("n" + String (k), inMask (mask, k) != (k == i) ? 1.0f : 0.0f);   // start from the scale shown
    set ("scale", (float) customScale);
    repaint();
}

// ---- editor ------------------------------------------------------------------------------------
PitchCorrectorEditor::PitchCorrectorEditor (PitchCorrectorProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);
    content.addAndMakeVisible (view);
    content.addAndMakeVisible (wheel);
    wheel.setTooltip ("Lit notes are in the scale. Click a note to add or remove it (the scale becomes Custom).");
    setupChoice (key, "KEY", "Key of the song.", "key");
    setupChoice (scale, "SCALE", "Notes the voice is tuned to. Chromatic = every semitone.", "scale");
    setupChoice (inputType, "VOICE", "Range of the voice. The right one tracks best; lower ranges need more latency.", "inputType");
    setupChoice (midiMode, "MIDI", "Target Notes: the nearest held MIDI note, any octave. Target Exact: the held note in its own octave.", "midiMode");
    setupToggle (live, "LIVE", "Almost no delay, to sing hearing yourself tuned. Transpose, Formant, Throat and MIDI need a few milliseconds more. Off = most accurate, for mixing.", "live");
    useKey.setTooltip ("Key heard in the singing. Click to use it.");
    useKey.onClick = [this]
    {
        const auto k = proc.detectedKey();
        if (k.key >= 0) { setParam ("key", (float) k.key); setParam ("scale", (float) k.scale); }
    };
    content.addAndMakeVisible (useKey);

    setupKnob (retune, "RETUNE", "Time to reach the note. 0 ms = instant, robotic. 10-30 ms = pop. 50 ms and more = natural.", "retune", xazaui::green);
    setupKnob (humanize, "HUMANIZE", "Tunes the centre of each note and keeps the singer's own vibrato and small bends.", "humanize", xazaui::green);
    setupKnob (flex, "FLEX", "Leaves expressive bends that are far from the note alone.", "flex", xazaui::green);
    setupToggle (hard, "HARD TUNE", "Jumps straight to the note, ignoring Retune and Humanize (effect sound).", "hard");
    setupToggle (classic, "CLASSIC", "Changes note the instant the voice crosses between two notes: more jumps and trills, for the obvious effect. Turn Hard Tune on too. Flex has no effect.", "classic");

    setupKnob (natVib, "SINGER'S", "Scales the singer's own vibrato before tuning (0 % removes it, 100 % leaves it).", "natVib", vibColour);
    setupKnob (vibDepth, "ADD DEPTH", "Depth of the added vibrato (0 = none).", "vibDepth", vibColour);
    setupKnob (vibRate, "RATE", "Speed of the added vibrato.", "vibRate", vibColour);
    setupKnob (vibDelay, "DELAY", "Time from the start of the note to the added vibrato.", "vibDelay", vibColour);
    setupKnob (vibOnset, "FADE IN", "Fade-in time of the added vibrato.", "vibOnset", vibColour);
    setupChoice (vibShape, "SHAPE", "Shape of the added vibrato.", "vibShape");
    setupKnob (transpose, "TRANSPOSE", "Pitch shift in semitones.", "transpose", targetColour);
    setupKnob (fine, "FINE", "Fine pitch shift in cents.", "fine", targetColour);
    setupKnob (formant, "FORMANT", "Voice character, independent of pitch (down = bigger, up = smaller).", "formant", targetColour);
    setupKnob (throat, "THROAT", "Simulated vocal tract length (100 % = unchanged).", "throat", targetColour);
    setupToggle (formantLock, "KEEP TIMBRE", "Keeps the voice character when transposing (off = chipmunk / giant effect).", "formantPreserve");
    setupKnob (tracking, "TRACKING", "Low = corrects only clear pitch. High = also rough or breathy sounds.", "tracking", xazaui::dim);
    setupKnob (a4, "A4", "Reference tuning.", "a4", xazaui::dim);
    setupKnob (mix, "MIX", "Corrected / original balance (time-aligned).", "mix", xazaui::green);
    setupKnob (output, "OUTPUT", "Output level.", "output", xazaui::dim);

    for (size_t k = 0; k < harmony.size(); ++k)
    {
        auto& h = harmony[k];
        const String id = "h" + String ((int) k + 1);
        setupChoice (h.interval, k == 0 ? "VOICE 1" : "VOICE 2", "Adds a second singer that follows the melody inside the key and scale of the song.", id + "Interval");
        setupKnob (h.level, "LEVEL", "Level of this harmony voice.", id + "Level", harmonyColour);
        setupKnob (h.pan, "PAN", "Position of this harmony voice (needs a stereo track).", id + "Pan", harmonyColour);
    }
    harmonyHint.setFont (xazaui::uiFont (13.0f));
    harmonyHint.setColour (Label::textColourId, xazaui::dim);
    content.addAndMakeVisible (harmonyHint);

    const char* tabNames[] = { "HARMONY", "VIBRATO", "VOICE", "SETUP" };
    for (int i = 0; i < numPages; ++i)
    {
        auto& t = tabs[(size_t) i];
        t.setButtonText (tabNames[i]);
        t.onClick = [this, i] { setPage (i); };
        content.addAndMakeVisible (t);
    }
    int id = 1;
    for (const auto& fp : PitchCorrectorProcessor::factoryPresets()) presets.addItem (fp.name, id++);
    presets.setTextWhenNothingSelected ("Factory presets");
    presets.setTooltip ("Presets change the correction, never the key, the scale or the voice.");
    presets.onChange = [this] { proc.applyFactoryPreset (presets.getSelectedId() - 1); };
    content.addAndMakeVisible (presets);
    latency.setJustificationType (Justification::centredRight);
    latency.setFont (xazaui::uiFont (12.0f, Font::bold));
    latency.setColour (Label::textColourId, xazaui::faceInk);
    content.addAndMakeVisible (latency);
    content.sendLookAndFeelChange();   // value boxes are created before the skin is known
    setPage (harmonyPage);
    updateKeyButton();
    setResizable (true, true);
    setResizeLimits (designW * 6 / 10, designH * 6 / 10, designW * 2, designH * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) designW / designH);
    setSize (designW, designH);
    startTimerHz (30);
}

PitchCorrectorEditor::~PitchCorrectorEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void PitchCorrectorEditor::setParam (const String& id, float value)
{
    if (auto* p = proc.state.getParameter (id)) { p->beginChangeGesture(); p->setValueNotifyingHost (p->convertTo0to1 (value)); p->endChangeGesture(); }
}

void PitchCorrectorEditor::setupKnob (Knob& k, const char* name, const char* tip, const String& paramId, Colour c)
{
    k.slider.setTextBoxStyle (Slider::TextBoxBelow, false, 74, 20);
    k.slider.setTooltip (tip);
    k.slider.setColour (Slider::rotarySliderFillColourId, c);
    k.label.setText (name, dontSendNotification);
    k.label.setJustificationType (Justification::centred);
    k.label.setFont (xazaui::uiFont (12.0f, Font::bold));
    k.attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.state, paramId, k.slider);
    content.addAndMakeVisible (k.slider);
    content.addAndMakeVisible (k.label);
}

void PitchCorrectorEditor::setupChoice (Choice& c, const char* name, const char* tip, const String& paramId)
{
    if (auto* p = dynamic_cast<AudioParameterChoice*> (proc.state.getParameter (paramId))) c.box.addItemList (p->choices, 1);
    c.box.setTooltip (tip);
    c.attachment = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (proc.state, paramId, c.box);
    c.label.setText (name, dontSendNotification);
    c.label.setJustificationType (Justification::centredLeft);
    c.label.setFont (xazaui::uiFont (12.0f, Font::bold));
    content.addAndMakeVisible (c.box);
    content.addAndMakeVisible (c.label);
}

void PitchCorrectorEditor::setupToggle (Toggle& t, const char* name, const char* tip, const String& paramId)
{
    t.button.setButtonText (name);
    t.button.setTooltip (tip);
    t.attachment = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.state, paramId, t.button);
    content.addAndMakeVisible (t.button);
}

void PitchCorrectorEditor::setPage (int newPage)
{
    page = newPage;
    for (int i = 0; i < numPages; ++i) tabs[(size_t) i].setToggleState (i == page, dontSendNotification);
    auto show = [] (bool on, std::initializer_list<Component*> list) { for (auto* c : list) c->setVisible (on); };
    for (auto& h : harmony) show (page == harmonyPage, { &h.interval.box, &h.interval.label, &h.level.slider, &h.level.label, &h.pan.slider, &h.pan.label });
    harmonyHint.setVisible (page == harmonyPage);
    show (page == vibratoPage, { &natVib.slider, &natVib.label, &vibDepth.slider, &vibDepth.label, &vibRate.slider, &vibRate.label, &vibDelay.slider, &vibDelay.label,
                                 &vibOnset.slider, &vibOnset.label, &vibShape.box, &vibShape.label });
    show (page == voicePage, { &transpose.slider, &transpose.label, &fine.slider, &fine.label, &formant.slider, &formant.label, &throat.slider, &throat.label, &formantLock.button });
    show (page == setupPage, { &tracking.slider, &tracking.label, &a4.slider, &a4.label });
}

void PitchCorrectorEditor::resized()
{
    content.setBounds (0, 0, designW, designH);
    content.setTransform (AffineTransform::scale ((float) getWidth() / designW, (float) getHeight() / designH));
    auto header = Rectangle<int> (0, 0, designW, 56).reduced (16, 12);
    presets.setBounds (header.removeFromRight (210));
    header.removeFromRight (14);
    live.button.setBounds (header.removeFromRight (84));
    latency.setBounds (header.removeFromRight (100));

    auto body = Rectangle<int> (0, 58, designW, designH - 58).reduced (16, 0).withTrimmedBottom (14);
    auto bottom = body.removeFromBottom (236);
    body.removeFromBottom (10);
    songArea = body.removeFromLeft (196);
    body.removeFromLeft (10);
    wheel.setBounds (body.removeFromRight (300));
    body.removeFromRight (10);
    view.setBounds (body);

    auto s = songArea.reduced (14, 8);
    s.removeFromTop (24);
    auto combo = [&] (Choice& c) { c.label.setBounds (s.removeFromTop (16)); c.box.setBounds (s.removeFromTop (32)); s.removeFromTop (12); };
    combo (key);
    combo (scale);
    useKey.setBounds (s.removeFromTop (46));
    s.removeFromTop (22);
    combo (inputType);
    combo (midiMode);

    auto place = [] (Knob& k, Rectangle<int> r) { k.label.setBounds (r.removeFromTop (18)); k.slider.setBounds (r); };
    tuneArea = bottom.removeFromLeft (506);
    bottom.removeFromLeft (10);
    outArea = bottom.removeFromRight (134);
    bottom.removeFromRight (10);
    pageArea = bottom;

    auto t = tuneArea.reduced (12, 8);
    t.removeFromTop (18);
    place (retune, t.removeFromLeft (200));
    t.removeFromLeft (8);
    auto effect = t.removeFromBottom (44);
    hard.button.setBounds (effect.removeFromLeft (effect.getWidth() / 2).reduced (6, 2));
    classic.button.setBounds (effect.reduced (6, 2));
    t.removeFromBottom (6);
    place (humanize, t.removeFromLeft (t.getWidth() / 2));
    place (flex, t);

    auto q = pageArea.reduced (12, 8);
    auto tabRow = q.removeFromTop (30);
    for (auto& b : tabs) { b.setBounds (tabRow.removeFromLeft (112)); tabRow.removeFromLeft (6); }
    q.removeFromTop (12);
    const int w = q.getWidth() / 5;
    auto v = q;
    harmonyHint.setBounds (v.removeFromBottom (26));
    for (auto& h : harmony)
    {
        auto half = v.removeFromLeft (q.getWidth() / 2).reduced (4, 0);
        auto left = half.removeFromLeft (half.getWidth() * 4 / 10);
        left.removeFromTop (22);
        h.interval.label.setBounds (left.removeFromTop (18)); h.interval.box.setBounds (left.removeFromTop (34));
        place (h.level, half.removeFromLeft (half.getWidth() / 2)); place (h.pan, half);
    }
    v = q;
    auto shape = v.removeFromBottom (34);
    vibShape.label.setBounds (shape.removeFromLeft (60)); vibShape.box.setBounds (shape.removeFromLeft (150));
    v.removeFromBottom (4);
    for (auto* k : { &natVib, &vibDepth, &vibRate, &vibDelay, &vibOnset }) place (*k, v.removeFromLeft (w));
    v = q;
    formantLock.button.setBounds (v.removeFromBottom (34).withWidth (210));
    v.removeFromBottom (4);
    for (auto* k : { &transpose, &fine, &formant, &throat }) place (*k, v.removeFromLeft (q.getWidth() / 4));
    v = q.withTrimmedBottom (38);
    place (tracking, v.removeFromLeft (w)); place (a4, v.removeFromLeft (w));

    auto o = outArea.reduced (10, 8);
    o.removeFromTop (18);
    place (mix, o.removeFromTop (o.getHeight() / 2));
    place (output, o);
}

void PitchCorrectorEditor::updateKeyButton()
{
    const auto k = proc.detectedKey();
    const auto name = k.key < 0 ? String() : PitchCorrectorProcessor::noteNames()[k.key] + (k.scale == 1 ? " major" : " minor");
    const bool inUse = k.key >= 0 && key.box.getSelectedItemIndex() == k.key && scale.box.getSelectedItemIndex() == k.scale;
    useKey.setEnabled (k.key >= 0 && ! inUse);
    useKey.setButtonText (k.key < 0 ? String ("Listening for the key...") : inUse ? name + " is the key heard" : "Heard " + name + ": use it");
}

void PitchCorrectorEditor::timerCallback()
{
    proc.popFrames ([this] (const DisplayFrame& f) { view.push (f); });
    wheel.show (view.last);
    view.repaint();
    updateKeyButton();
    const auto rate = proc.getSampleRate();
    latency.setText (rate > 0.0 ? String (proc.latencySamples() * 1000.0 / rate, 1) + " ms" : String(), dontSendNotification);
    const bool inKey = scale.box.getSelectedItemIndex() > 0;
    const bool any = harmony[0].interval.box.getSelectedItemIndex() > 0 || harmony[1].interval.box.getSelectedItemIndex() > 0;
    harmonyHint.setText (any && ! inKey ? "Choose the key and scale of the song so that the harmony stays in tune with it."
                                        : "Choose an interval: the harmony moves with the melody inside the key.", dontSendNotification);
    harmonyHint.setColour (Label::textColourId, any && ! inKey ? targetColour : xazaui::dim);
    const bool free = ! hard.button.getToggleState();
    for (auto* k : { &retune, &humanize, &flex }) if (k->slider.isEnabled() != free) k->slider.setEnabled (free);
}

void PitchCorrectorEditor::paint (Graphics& g)
{
    using namespace xazaui;
    g.addTransform (content.getTransform());
    lnf.paintFace (g, content, designW, designH);
    panelBox (g, songArea, "SONG", 0);
    panelBox (g, tuneArea, "CORRECTION", 1);
    panelBox (g, pageArea, {}, 2);
    panelBox (g, outArea, "OUTPUT", 3);
}
