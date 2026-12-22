#include "PluginEditor.h"

using namespace juce;


namespace
{
using namespace xaza::ned;
const juce::Colour origColour (xazaui::serDim), noteColour (xazaui::serB), movedColour (xazaui::serA);
juce::String noteName (float midi)
{
    static const char* names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    const int n = (int) std::lround (midi);
    return juce::String (names[((n % 12) + 12) % 12]) + juce::String (n / 12 - 1);
}
constexpr double frameSec = 1.0 / GraphTrack::framesPerSecond;
juce::String cents (float midi) { const int c = juce::roundToInt ((midi - std::round (midi)) * 100.0f); return (c > 0 ? "+" : "") + juce::String (c) + " ct"; }
/** Puts the selected notes exactly on the nearest note of the scale. */
void snapSelected (std::vector<Note>& notes, const Macros& m) { for (auto& n : notes) if (n.selected) n.shift = nearestInScale (n.newCenter(), m.scale) - n.center; }
}

using namespace juce;

float NoteView::xOf (double s) const { const auto p = plotArea(); return p.getX() + (float) ((s - viewStart) / viewSeconds) * p.getWidth(); }
double NoteView::secondsAt (float x) const { const auto p = plotArea(); return viewStart + (x - p.getX()) / p.getWidth() * viewSeconds; }
float NoteView::yOf (float m) const { const auto p = plotArea(); return p.getCentreY() - (m - centre) * p.getHeight() / semisVisible; }
float NoteView::midiAt (float y) const { const auto p = plotArea(); return centre - (y - p.getCentreY()) * semisVisible / p.getHeight(); }

int NoteView::noteAt (Point<float> pt) const
{
    const auto m = proc.macros();
    for (int i = 0; i < (int) proc.notes.size(); ++i)
    {
        const auto& n = proc.notes[(size_t) i];
        const float fc = finalCenter (n, m);
        if (Rectangle<float>::leftTopRightBottom (xOf (n.start * frameSec), yOf (fc + 0.5f), xOf (n.end * frameSec), yOf (fc - 0.5f)).contains (pt)) return i;
    }
    return -1;
}

void NoteView::followPlayhead (double t)
{
    if (t < viewStart || t > viewStart + viewSeconds * 0.9) viewStart = jmax (0.0, t - viewSeconds * 0.1);
}

void NoteView::fitToTake()
{
    const auto& notes = proc.notes;
    if (notes.empty()) return;
    float lo = 200, hi = -200;
    for (const auto& n : notes) { lo = jmin (lo, n.newCenter()); hi = jmax (hi, n.newCenter()); }
    centre = 0.5f * (lo + hi);
    semisVisible = jlimit (8.0f, 48.0f, hi - lo + 6.0f);
    viewStart = jmax (0.0, notes.front().start * frameSec - 0.3);
    viewSeconds = jlimit (1.0, 600.0, notes.back().end * frameSec + 0.3 - viewStart);
    repaint();
}

void NoteView::paint (Graphics& g)
{
    using namespace xazaui;
    XAZA_SCREEN;
    const auto all = getLocalBounds().toFloat();
    screenBox (g, all);
    g.setColour (dim); g.setFont (xazaui::uiFont (11.0f, Font::bold));
    g.drawText ("TAKE", all.reduced (12.0f, 8.0f).removeFromTop (16).toNearestInt(), Justification::centredLeft);
    const std::pair<Colour, const char*> legend[] = { { origColour, "SUNG" }, { green, "EDITED" }, { noteColour, "NOTE" }, { movedColour, "MOVED" }, { red, "CHECK" } };
    float lx = all.getRight() - 12 - 5 * 80.0f;
    for (const auto& [col, name] : legend)
    {
        g.setColour (col); g.fillRect (lx, all.getY() + 15.0f, 14.0f, 3.0f);
        g.setColour (dim); g.drawText (name, (int) lx + 18, (int) all.getY() + 8, 60, 16, Justification::centredLeft);
        lx += 80.0f;
    }
    const auto p = plotArea();
    xazaui::screenFill (g, p);
    g.setFont (xazaui::uiFont (10.0f));
    const auto scaleMask = proc.macros().scale == 0x0fff ? (uint16_t) 0x0ab5 : proc.macros().scale;
    for (int m = (int) std::floor (centre - semisVisible / 2) - 1; m <= (int) std::ceil (centre + semisVisible / 2) + 1; ++m)
    {
        const float yc = yOf ((float) m), h = p.getHeight() / semisVisible;
        if (yc < p.getY() - h || yc > p.getBottom() + h) continue;
        const bool black = ((scaleMask >> (((m % 12) + 12) % 12)) & 1) == 0;   // out of the scale (chromatic: the black keys)
        if (! black) { g.setColour (panel.withAlpha (0.35f)); g.fillRect (Rectangle<float> (p.getX(), yc - h * 0.5f, p.getWidth(), h).getIntersection (p)); }
        g.setColour (panelEdge.withAlpha (0.6f)); g.drawHorizontalLine ((int) (yc + h * 0.5f), p.getX(), p.getRight());
        if (h > 9.0f && yc > p.getY() + 4 && yc < p.getBottom() - 4)
        {
            g.setColour (black ? dim.withAlpha (0.5f) : text.withAlpha (0.75f));
            g.drawText (noteName ((float) m), (int) p.getX() - 36, (int) yc - 6, 32, 12, Justification::centredRight);
        }
    }
    // time grid
    const double step = viewSeconds > 60 ? 10.0 : viewSeconds > 20 ? 5.0 : viewSeconds > 6 ? 1.0 : 0.5;
    for (double t = std::ceil (viewStart / step) * step; t < viewStart + viewSeconds; t += step)
    {
        g.setColour (panelEdge); g.drawVerticalLine ((int) xOf (t), p.getY(), p.getBottom());
        g.setColour (dim.withAlpha (0.7f)); g.drawText (String (t, step < 1 ? 1 : 0) + " s", (int) xOf (t) - 25, (int) p.getBottom() + 1, 50, 12, Justification::centred);
    }
    g.saveState(); g.reduceClipRegion (p.toNearestInt());
    const auto& tr = proc.track();
    const auto m = proc.macros();
    // notes
    for (const auto& n : proc.notes)
    {
        const float fc = finalCenter (n, m);
        auto r = Rectangle<float>::leftTopRightBottom (xOf (n.start * frameSec), yOf (fc + 0.45f), xOf (n.end * frameSec), yOf (fc - 0.45f));
        if (r.getRight() < p.getX() || r.getX() > p.getRight()) continue;
        const Colour col = n.isMoved() ? movedColour : noteColour;   // moved by the user, not by the correction
        g.setColour (col.withAlpha (n.selected ? 0.55f : 0.28f)); g.fillRoundedRectangle (r, 4.0f);
        g.setColour (n.selected ? text : col.withAlpha (0.8f)); g.drawRoundedRectangle (r, 4.0f, n.selected ? 2.0f : 1.0f);
        if (needsCheck (n, m)) { g.setColour (red); g.drawRoundedRectangle (r.expanded (3.0f), 6.0f, 2.0f); }
    }
    // pitch curves
    const int f0 = jmax (0, (int) (viewStart * GraphTrack::framesPerSecond) - 1), f1 = jmin (tr.numFrames(), (int) ((viewStart + viewSeconds) * GraphTrack::framesPerSecond) + 2);
    const int stride = jmax (1, (f1 - f0) / (int) (p.getWidth() * 2));
    for (int pass = 0; pass < 2; ++pass)
    {
        Path path; bool started = false;
        for (int f = f0; f < f1; f += stride)
        {
            const float d = tr.detected (f);
            if (d <= 0.0f) { started = false; continue; }
            const float v = pass == 0 ? d : d + tr.edit (f);
            const float x = xOf ((f + 0.5) * frameSec), y = yOf (v);
            if (! started) { path.startNewSubPath (x, y); started = true; } else path.lineTo (x, y);
        }
        g.setColour (pass == 0 ? origColour.withAlpha (0.8f) : green); g.strokePath (path, PathStrokeType (pass == 0 ? 1.2f : 1.8f));
    }
    // playhead
    const float px = xOf (proc.playheadSeconds());
    g.setColour (proc.isRecording() ? red : text.withAlpha (0.8f)); g.drawVerticalLine ((int) px, p.getY(), p.getBottom());
    g.restoreState();
    g.setColour (proc.isRecording() ? red : text); g.setFont (xazaui::uiFont (13.0f));
    g.drawText (status(), all.reduced (12.0f, 7.0f).removeFromBottom (20.0f), Justification::centredLeft);
    if (proc.notes.empty())
    {
        g.setColour (dim); g.setFont (xazaui::uiFont (13.0f, Font::bold));
        g.drawText ("No take yet: turn RECORD on, play the vocal in the host, then turn RECORD off. The notes appear here for editing.",
                    p.reduced (30).toNearestInt(), Justification::centred);
    }
}

String NoteView::status() const
{
    if (proc.isRecording()) return "RECORDING: play the song in the host to capture the voice. What was sung before in that part is replaced.";
    const auto& notes = proc.notes;
    if (notes.empty()) return {};
    int selected = 0; const Note* one = nullptr;
    for (const auto& n : notes) if (n.selected) { ++selected; one = &n; }
    if (selected == 1)
    {
        const float to = finalCenter (*one, proc.macros());
        return "Sung " + noteName (one->center) + " " + cents (one->center) + ", now " + noteName (to) + " " + cents (to) + ".  Drag to move, right click for more.";
    }
    if (selected > 1) return String (selected) + " notes selected. Drag one of them to move them all.";
    const int doubtful = proc.notesToCheck();
    return String ((int) notes.size()) + " notes. " + (doubtful > 0 ? String (doubtful) + " worth a listen: out of tune, or sung between two notes." : String ("Nothing left to check."));
}

void NoteView::nextToCheck()
{
    auto& notes = proc.notes;
    const auto m = proc.macros();
    int from = -1;
    for (int i = 0; i < (int) notes.size(); ++i) if (notes[(size_t) i].selected) from = i;
    if (from >= 0 && ! notes[(size_t) from].ok && needsCheck (notes[(size_t) from], m)) notes[(size_t) from].ok = true;   // looked at and left as it is
    for (auto& n : notes) n.selected = false;
    for (int k = 1; k <= (int) notes.size(); ++k)
    {
        auto& n = notes[(size_t) ((from + k) % (int) notes.size())];
        if (! needsCheck (n, m)) continue;
        n.selected = true;
        const double mid = 0.5 * (n.start + n.end) * frameSec;
        if (mid < viewStart + 0.1 * viewSeconds || mid > viewStart + 0.9 * viewSeconds) viewStart = jmax (0.0, mid - 0.4 * viewSeconds);
        if (std::abs (finalCenter (n, m) - centre) > 0.4f * semisVisible) centre = finalCenter (n, m);
        break;
    }
    repaint();
}

void NoteView::showNoteMenu (int note, int frame)
{
    const auto m = proc.macros();
    const auto& n = proc.notes[(size_t) note];
    PopupMenu menu;
    menu.addItem (1, "Cut here", frame - n.start >= 3 && n.end - frame >= 3);
    menu.addItem (2, "Join selected notes");
    menu.addSeparator();
    // the notes of the scale around the sung pitch
    std::vector<float> choices;
    for (int k = (int) std::ceil (n.center) + 3; k >= (int) std::floor (n.center) - 3; --k)
        if ((m.scale >> (((k % 12) + 12) % 12)) & 1) choices.push_back ((float) k);
    for (size_t i = 0; i < choices.size(); ++i)
        menu.addItem (100 + (int) i, "Move to " + noteName (choices[i]), true, std::abs (finalCenter (n, m) - choices[i]) < 0.02f);
    menu.addItem (3, "Octave up");
    menu.addItem (4, "Octave down");
    menu.addSeparator();
    menu.addItem (5, "Reset (as sung)");
    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (this).withMousePosition(),
        [safe = Component::SafePointer<NoteView> (this), note, frame, choices] (int id)
        {
            if (safe == nullptr || id == 0) return;
            auto& p = safe->proc;
            if (note >= (int) p.notes.size()) return;
            p.beginEdit();
            auto each = [&p] (auto&& fn) { for (auto& k : p.notes) if (k.selected) fn (k); };
            if (id == 1) splitNote (p.track(), p.notes, note, frame);
            else if (id == 2) joinSelected (p.track(), p.notes);
            else if (id == 3 || id == 4) each ([id, m = p.macros()] (Note& k) { k.shift = finalCenter (k, m) - k.center + (id == 3 ? 12.0f : -12.0f); });
            else if (id == 5) each ([] (Note& k) { k.shift = 0.0f; k.drift = -1.0f; });
            else if (id >= 100) p.notes[(size_t) note].shift = choices[(size_t) (id - 100)] - p.notes[(size_t) note].center;
            p.markDirty();
            safe->repaint();
        });
}

void NoteView::mouseDown (const MouseEvent& e)
{
    dragNote = noteAt (e.position);
    edited = false;
    auto& notes = proc.notes;
    if (e.mods.isPopupMenu())
    {
        const int hit = dragNote;
        dragNote = -1;
        if (hit < 0) return;
        if (! notes[(size_t) hit].selected) { for (auto& o : notes) o.selected = false; notes[(size_t) hit].selected = true; }
        repaint();
        showNoteMenu (hit, GraphTrack::frameOf (secondsAt (e.position.x)));
        return;
    }
    if (dragNote >= 0)
    {
        auto& n = notes[(size_t) dragNote];
        if (e.mods.isShiftDown()) n.selected = ! n.selected;
        else if (! n.selected) { for (auto& o : notes) o.selected = false; n.selected = true; }
        dragStartY = e.position.y;
        dragStartShift.clear();
        for (const auto& o : notes) dragStartShift.push_back (finalCenter (o, proc.macros()) - o.center);   // from where it sounds now
    }
    else
    {
        if (! e.mods.isShiftDown()) for (auto& o : notes) o.selected = false;
        panning = true; panStart = viewStart; follow = false;
    }
    repaint();
}

void NoteView::mouseDrag (const MouseEvent& e)
{
    auto& notes = proc.notes;
    if (dragNote >= 0 && dragNote < (int) notes.size() && dragStartShift.size() == notes.size())
    {
        if (! edited && std::abs (e.position.y - dragStartY) < 3.0f) return;   // a click, not a drag
        if (! edited) { proc.beginEdit(); edited = true; }
        float delta = midiAt (e.position.y) - midiAt (dragStartY);
        if (! e.mods.isAltDown())
        {   // semitone steps: the grabbed note's final centre lands on a semitone
            const auto& g = notes[(size_t) dragNote];
            const float start = g.center + dragStartShift[(size_t) dragNote];
            delta = std::round (start + delta) - start;
        }
        for (size_t i = 0; i < notes.size(); ++i)
            if (notes[i].selected) notes[i].shift = dragStartShift[i] + delta;
        proc.markDirty();
        repaint();
    }
    else if (panning)
    {
        const double dt = (e.position.x - e.mouseDownPosition.x) / plotArea().getWidth() * viewSeconds;
        viewStart = jmax (0.0, panStart - dt);
        repaint();
    }
}

void NoteView::mouseUp (const MouseEvent&) { dragNote = -1; panning = false; }

void NoteView::mouseDoubleClick (const MouseEvent& e)
{
    const int i = noteAt (e.position);
    if (i >= 0) { proc.beginEdit(); proc.notes[(size_t) i].shift = 0.0f; proc.notes[(size_t) i].drift = -1.0f; proc.markDirty(); repaint(); }
}

void NoteView::mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& w)
{
    if (e.mods.isCommandDown() || e.mods.isCtrlDown())
    {
        const double at = secondsAt (e.position.x);
        viewSeconds = jlimit (0.5, 600.0, viewSeconds * (w.deltaY > 0 ? 0.8 : 1.25));
        viewStart = jmax (0.0, at - (at - viewStart) * (w.deltaY > 0 ? 0.8 : 1.25));
    }
    else if (e.mods.isShiftDown() || std::abs (w.deltaX) > std::abs (w.deltaY))
        viewStart = jmax (0.0, viewStart - (w.deltaX != 0.0f ? w.deltaX : w.deltaY) * viewSeconds * 0.3);
    else
        centre += w.deltaY * 3.0f;
    follow = false;
    repaint();
}

NoteEditorEditor::NoteEditorEditor (NoteEditorProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);
    content.addAndMakeVisible (visual);
    content.addAndMakeVisible (view);
    setupKnob (centreK, "PITCH CENTRE", "Moves every note that you have not moved toward the nearest note of the scale (0-100 %).", "centre", xazaui::green);
    setupKnob (driftK, "PITCH DRIFT", "Removes the slow wander of the pitch inside each note (vibrato stays).", "drift", xazaui::green);
    setupKnob (vibratoK, "VIBRATO", "Scales the singer's vibrato (0 % = straight notes, 100 % = as sung).", "vibrato", xazaui::green);
    setupKnob (formant, "FORMANT", "Moves the vocal tract resonances of the voice (down = bigger, up = smaller).", "formant", movedColour);
    setupKnob (throat, "THROAT", "Simulated vocal tract length (100 % = unchanged).", "throat", movedColour);
    setupKnob (mix, "MIX", "Edited / original balance (time-aligned).", "mix", xazaui::dim);
    setupKnob (output, "OUTPUT", "Output level.", "output", xazaui::dim);
    setupChoice (key, "KEY", "Key of the song.", "key");
    setupChoice (scale, "SCALE", "Notes the take is tuned to. Chromatic = every semitone.", "scale");
    setupChoice (inputType, "VOICE", "Range of the voice (and latency). Set it before recording.", "inputType");
    record.setTooltip ("While on and the host plays, the input is captured (and heard unchanged). Turn off to split the take into notes.");
    recordAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.state, "record", record);
    formantLockAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.state, "formantPreserve", formantLock);
    formantLock.setTooltip ("Keeps the formants when a note is moved (off = chipmunk / giant effect).");
    follow.setToggleState (true, dontSendNotification);
    follow.onClick = [this] { view.follow = follow.getToggleState(); };
    follow.setTooltip ("Scroll with the host playhead.");
    for (auto* b : { &record, &formantLock, &follow }) content.addAndMakeVisible (*b);
    fixTake.onClick = [this] { proc.fixTake(); view.repaint(); };
    check.onClick = [this] { view.nextToCheck(); follow.setToggleState (false, dontSendNotification); view.follow = false; };
    undo.onClick = [this] { proc.undo(); view.repaint(); };
    redo.onClick = [this] { proc.redo(); view.repaint(); };
    snap.onClick = [this] { proc.beginEdit(); snapSelected (proc.notes, proc.macros()); proc.markDirty(); view.repaint(); };
    resetSel.onClick = [this] { editSelected ([] (Note& n) { n.shift = 0.0f; n.drift = -1.0f; n.ok = false; }); };
    split.onClick = [this]
    {
        // at the playhead if it stands on the note, otherwise in the middle
        const int at = GraphTrack::frameOf (proc.playheadSeconds());
        proc.beginEdit();
        for (int i = (int) proc.notes.size(); --i >= 0;)
            if (const auto& n = proc.notes[(size_t) i]; n.selected) splitNote (proc.track(), proc.notes, i, at > n.start + 3 && at < n.end - 3 ? at : (n.start + n.end) / 2);
        proc.markDirty(); view.repaint();
    };
    join.onClick = [this] { proc.beginEdit(); joinSelected (proc.track(), proc.notes); proc.markDirty(); view.repaint(); };
    selectAll.onClick = [this] { for (auto& n : proc.notes) n.selected = true; view.repaint(); };
    redetect.onClick = [this] { proc.beginEdit(); proc.redetect(); view.repaint(); };
    clearTake.onClick = [this] { proc.clearTake(); view.repaint(); };
    fit.onClick = [this] { view.fitToTake(); view.follow = false; follow.setToggleState (false, dontSendNotification); };
    fixTake.setTooltip ("Tunes the whole take in one click: finds the key if the scale is Chromatic, puts every note on it and keeps the vibrato.");
    check.setTooltip ("Jumps to the next note worth a listen: out of tune, or sung between two notes, where the automatic choice may be wrong.");
    undo.setTooltip ("Takes back the last change to the notes.");
    redo.setTooltip ("Repeats the change you took back.");
    snap.setTooltip ("Puts the selected notes exactly on the nearest note of the scale.");
    resetSel.setTooltip ("Selected notes back to how they were sung (double click does it for one note).");
    split.setTooltip ("Cuts the selected note at the playhead, or in the middle. Right click on a note cuts it at the mouse.");
    join.setTooltip ("Joins the selected notes that touch each other.");
    redetect.setTooltip ("Splits the take into notes again (your moves are kept, your cuts are not).");
    clearTake.setTooltip ("Forgets the captured take and all edits.");
    for (auto* b : { &fixTake, &check, &undo, &redo, &snap, &resetSel, &split, &join, &selectAll, &redetect, &clearTake, &fit })
    {
        b->setColour (TextButton::buttonColourId, xazaui::panel);
        b->setColour (TextButton::textColourOffId, xazaui::text);
        content.addAndMakeVisible (*b);
    }
    midi.setTooltip ("Drag this onto a track of your DAW: the melody you sang, tuned, as MIDI notes for a synth, an 808 or a double. Click to save it as a file.");
    content.addAndMakeVisible (midi);
    int id = 1;
    for (const auto& fp : NoteEditorProcessor::factoryPresets()) presets.addItem (fp.name, id++);
    presets.setTextWhenNothingSelected ("Factory presets");
    presets.onChange = [this] { proc.applyFactoryPreset (presets.getSelectedId() - 1); };
    content.addAndMakeVisible (presets);
    content.sendLookAndFeelChange();   // value boxes are created before the skin is known
    setResizable (true, true);
    setResizeLimits (fullW * 6 / 10, fullH * 6 / 10, fullW * 2, fullH * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) fullW / fullH);
    setSize (fullW, fullH);
    view.fitToTake();
    startTimerHz (30);
}

NoteEditorEditor::~NoteEditorEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void NoteEditorEditor::editSelected (std::function<void (Note&)> fn)
{
    proc.beginEdit();
    for (auto& n : proc.notes) if (n.selected) fn (n);
    proc.markDirty();
    view.repaint();
}

void NoteEditorEditor::setupKnob (Knob& k, const char* name, const char* tip, const String& paramId, Colour c)
{
    k.slider.setTextBoxStyle (Slider::TextBoxBelow, false, 70, 18);
    k.slider.setTooltip (tip);
    k.slider.setColour (Slider::rotarySliderFillColourId, c);
    k.label.setText (name, dontSendNotification);
    k.label.setJustificationType (Justification::centred);
    k.label.setFont (xazaui::uiFont (11.0f, Font::bold));
    k.attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.state, paramId, k.slider);
    content.addAndMakeVisible (k.slider);
    content.addAndMakeVisible (k.label);
}

void NoteEditorEditor::setupChoice (Choice& c, const char* name, const char* tip, const String& paramId)
{
    if (auto* p = dynamic_cast<AudioParameterChoice*> (proc.state.getParameter (paramId))) c.box.addItemList (p->choices, 1);
    c.box.setTooltip (tip);
    c.attachment = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (proc.state, paramId, c.box);
    c.label.setText (name, dontSendNotification);
    c.label.setFont (xazaui::uiFont (11.0f, Font::bold));
    content.addAndMakeVisible (c.box);
    content.addAndMakeVisible (c.label);
}

void NoteEditorEditor::resized()
{
    content.setBounds (0, 0, fullW, fullH);
    content.setTransform (AffineTransform::scale ((float) getWidth() / fullW, (float) getHeight() / fullH));
    auto header = Rectangle<int> (0, 0, designW, 56).reduced (16, 12);
    presets.setBounds (header.removeFromRight (200));
    header.removeFromRight (16);
    record.setBounds (header.removeFromRight (110));
    header.removeFromRight (8);
    follow.setBounds (header.removeFromRight (90));
    header.removeFromRight (8);
    fit.setBounds (header.removeFromRight (60));
    header.removeFromRight (8);
    clearTake.setBounds (header.removeFromRight (110));
    auto body = Rectangle<int> (0, 56, designW, designH - 56).reduced (16, 10);
    auto bottom = body.removeFromBottom (170);
    body.removeFromBottom (8);
    view.setBounds (body);
    songArea = bottom.removeFromLeft (206); bottom.removeFromLeft (10);
    corrArea = bottom.removeFromLeft (320); bottom.removeFromLeft (10);
    notesArea = bottom.removeFromLeft (270); bottom.removeFromLeft (10);
    midiArea = bottom.removeFromRight (112); bottom.removeFromRight (10);
    voiceArea = bottom;
    auto place = [] (Knob& k, Rectangle<int> r) { r = r.reduced (2, 0); k.label.setBounds (r.removeFromTop (14)); k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, juce::jmin (70, r.getWidth()), 18); k.slider.setBounds (r); };
    auto a = songArea.reduced (10, 8); a.removeFromTop (26);
    for (auto* c : { &key, &scale, &inputType })
    {
        auto r = a.removeFromTop (30); a.removeFromTop (8);
        c->label.setBounds (r.removeFromLeft (54)); c->box.setBounds (r);
    }
    a = corrArea.reduced (8, 6); a.removeFromTop (20);
    auto buttons = a.removeFromBottom (32).reduced (2, 0); a.removeFromBottom (4);
    fixTake.setBounds (buttons.removeFromLeft (buttons.getWidth() / 2 - 3)); buttons.removeFromLeft (6); check.setBounds (buttons);
    const int wc = a.getWidth() / 3;
    place (centreK, a.removeFromLeft (wc)); place (driftK, a.removeFromLeft (wc)); place (vibratoK, a);
    a = notesArea.reduced (10, 8); a.removeFromTop (22);
    TextButton* rows[4][2] = { { &undo, &redo }, { &snap, &resetSel }, { &split, &join }, { &selectAll, &redetect } };
    for (auto& row : rows)
    {
        auto r = a.removeFromTop (28); a.removeFromTop (5);
        row[0]->setBounds (r.removeFromLeft (r.getWidth() / 2 - 3)); r.removeFromLeft (6); row[1]->setBounds (r);
    }
    a = voiceArea.reduced (6, 6); a.removeFromTop (20);
    formantLock.setBounds (a.removeFromBottom (28).withSizeKeepingCentre (170, 28)); a.removeFromBottom (4);
    const int wv = a.getWidth() / 4;
    place (formant, a.removeFromLeft (wv)); place (throat, a.removeFromLeft (wv)); place (mix, a.removeFromLeft (wv)); place (output, a);
    midi.setBounds (midiArea.reduced (8, 8).withTrimmedTop (20));
    visual.place (content, Rectangle<int> (0, 56, designW, designH - 56).reduced (16, 10), { &songArea, &corrArea, &notesArea, &voiceArea, &midiArea });
}

void NoteEditorEditor::timerCallback()
{
    if (view.follow && proc.hostIsPlaying()) view.followPlayhead (proc.playheadSeconds());
    view.repaint();
    const int doubtful = proc.notesToCheck();
    const bool any = ! proc.notes.empty() && ! proc.isRecording();
    check.setButtonText (doubtful > 0 ? "CHECK NEXT (" + String (doubtful) + ")" : String ("ALL CHECKED"));
    auto enable = [] (Component& c, bool on) { if (c.isEnabled() != on) c.setEnabled (on); };
    enable (check, any && doubtful > 0); enable (fixTake, any); enable (midi, any);
    enable (undo, proc.canUndo() && ! proc.isRecording()); enable (redo, proc.canRedo() && ! proc.isRecording());
    const bool selected = any && std::any_of (proc.notes.begin(), proc.notes.end(), [] (const Note& n) { return n.selected; });
    for (auto* b : { &snap, &resetSel, &split, &join }) enable (*b, selected);
}

void NoteEditorEditor::paint (Graphics& g)
{
    using namespace xazaui;
    g.addTransform (content.getTransform());
    lnf.paintFace (g, content, fullW, fullH);
    const std::pair<Rectangle<int>, const char*> groups[] = { { songArea, "SONG" }, { corrArea, "CORRECTION" }, { notesArea, "NOTES" }, { voiceArea, "VOICE / OUTPUT" }, { midiArea, "MIDI" } };
    int i = 0;
    for (const auto& [a, name] : groups) panelBox (g, a, name, i++);
}

// ---- melody as MIDI ----------------------------------------------------------------------------
void MidiTile::paint (Graphics& g)
{
    using namespace xazaui;
    const auto a = getLocalBounds().toFloat().reduced (1.0f);
    const Colour ink = xazaui::text.withAlpha (isEnabled() ? 1.0f : 0.4f);
    Path edge, dashed;
    edge.addRoundedRectangle (a, 6.0f);
    const float dash[] = { 5.0f, 4.0f };
    PathStrokeType (1.5f).createDashedStroke (dashed, edge, dash, 2);
    g.setColour (ink); g.fillPath (dashed);
    const float w = a.getWidth(), y0 = a.getY() + 16.0f;
    const Rectangle<float> bars[] = { { 0.12f, 24, 0.22f, 7 }, { 0.36f, 12, 0.14f, 7 }, { 0.52f, 0, 0.24f, 7 }, { 0.78f, 18, 0.12f, 7 } };
    for (const auto& b : bars) g.fillRoundedRectangle (a.getX() + b.getX() * w, y0 + b.getY(), b.getWidth() * w, b.getHeight(), 2.0f);
    g.setFont (uiFont (12.0f, Font::bold));
    g.drawFittedText ("DRAG THE MELODY TO A TRACK", getLocalBounds().reduced (6).removeFromBottom (56), Justification::centred, 3);
}

File MidiTile::writeTemporary() const
{
    const auto f = File::getSpecialLocation (File::tempDirectory).getChildFile ("XAZA Note Editor melody.mid");
    return proc.writeMidi (f) ? f : File();
}

void MidiTile::mouseDrag (const MouseEvent& e)
{
    if (dragging || ! isEnabled() || e.getDistanceFromDragStart() < 6) return;
    dragging = true;
    const auto f = writeTemporary();
    if (f != File()) DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this);
}

void MidiTile::mouseUp (const MouseEvent& e)
{
    const bool clicked = ! dragging && isEnabled() && e.getDistanceFromDragStart() < 6;
    dragging = false;
    if (! clicked) return;
    chooser = std::make_unique<FileChooser> ("Save the melody as MIDI", File::getSpecialLocation (File::userDocumentsDirectory).getChildFile ("melody.mid"), "*.mid");
    chooser->launchAsync (FileBrowserComponent::saveMode | FileBrowserComponent::canSelectFiles | FileBrowserComponent::warnAboutOverwriting,
        [safe = SafePointer<MidiTile> (this)] (const FileChooser& c)
        {
            if (safe != nullptr && c.getResult() != File()) safe->proc.writeMidi (c.getResult().withFileExtension ("mid"));
        });
}
