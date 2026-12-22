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
using namespace xaza::ned;
const juce::Colour origColour (0xff8a939b), noteColour (0xff4fb3e8), movedColour (0xffe0b341);
juce::String noteName (float midi)
{
    static const char* names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    const int n = (int) std::lround (midi);
    return juce::String (names[((n % 12) + 12) % 12]) + juce::String (n / 12 - 1);
}
constexpr double frameSec = 1.0 / GraphTrack::framesPerSecond;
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
    const auto all = getLocalBounds().toFloat();
    g.setColour (panel); g.fillRoundedRectangle (all, 4.0f);
    g.setColour (panelEdge); g.drawRoundedRectangle (all, 4.0f, 1.0f);
    g.setColour (dim); g.setFont (FontOptions (11.0f, Font::bold));
    g.drawText ("TAKE", all.reduced (12.0f, 8.0f).removeFromTop (16).toNearestInt(), Justification::centredLeft);
    const std::pair<Colour, const char*> legend[] = { { origColour, "SUNG" }, { green, "EDITED" }, { noteColour, "NOTE" }, { movedColour, "MOVED" } };
    float lx = all.getRight() - 12 - 4 * 80.0f;
    for (const auto& [col, name] : legend)
    {
        g.setColour (col); g.fillRect (lx, all.getY() + 15.0f, 14.0f, 3.0f);
        g.setColour (dim); g.drawText (name, (int) lx + 18, (int) all.getY() + 8, 60, 16, Justification::centredLeft);
        lx += 80.0f;
    }
    const auto p = plotArea();
    g.setColour (background); g.fillRect (p);
    g.setFont (FontOptions (10.0f));
    for (int m = (int) std::floor (centre - semisVisible / 2) - 1; m <= (int) std::ceil (centre + semisVisible / 2) + 1; ++m)
    {
        const float yc = yOf ((float) m), h = p.getHeight() / semisVisible;
        if (yc < p.getY() - h || yc > p.getBottom() + h) continue;
        const bool black = (0x54a >> (((m % 12) + 12) % 12)) & 1;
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
        const bool moved = std::abs (n.shift) > 1.0e-4f;   // moved by the user (macro corrections stay blue)
        const Colour col = moved ? movedColour : noteColour;
        g.setColour (col.withAlpha (n.selected ? 0.55f : 0.28f)); g.fillRoundedRectangle (r, 4.0f);
        g.setColour (n.selected ? text : col.withAlpha (0.8f)); g.drawRoundedRectangle (r, 4.0f, n.selected ? 2.0f : 1.0f);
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
            const float x = xOf (f * frameSec), y = yOf (v);
            if (! started) { path.startNewSubPath (x, y); started = true; } else path.lineTo (x, y);
        }
        g.setColour (pass == 0 ? origColour.withAlpha (0.8f) : green); g.strokePath (path, PathStrokeType (pass == 0 ? 1.2f : 1.8f));
    }
    // playhead
    const float px = xOf (proc.playheadSeconds());
    g.setColour (proc.isRecording() ? red : text.withAlpha (0.8f)); g.drawVerticalLine ((int) px, p.getY(), p.getBottom());
    g.restoreState();
    if (proc.notes.empty())
    {
        g.setColour (dim); g.setFont (FontOptions (13.0f, Font::bold));
        g.drawText ("No take yet: turn RECORD on, play the vocal in the host, then turn RECORD off. The notes appear here for editing.",
                    p.reduced (30).toNearestInt(), Justification::centred);
    }
}

void NoteView::mouseDown (const MouseEvent& e)
{
    dragNote = noteAt (e.position);
    auto& notes = proc.notes;
    if (dragNote >= 0)
    {
        auto& n = notes[(size_t) dragNote];
        if (e.mods.isShiftDown()) n.selected = ! n.selected;
        else if (! n.selected) { for (auto& o : notes) o.selected = false; n.selected = true; }
        dragStartY = e.position.y;
        dragStartShift.clear();
        for (const auto& o : notes) dragStartShift.push_back (o.shift);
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
    if (i >= 0) { proc.notes[(size_t) i].shift = 0.0f; proc.notes[(size_t) i].drift = -1.0f; proc.markDirty(); repaint(); }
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
    content.addAndMakeVisible (view);
    setupKnob (centreK, "PITCH CENTRE", "Moves every note that you have not moved toward the nearest semitone (0-100 %).", "centre", xazaui::green);
    setupKnob (driftK, "PITCH DRIFT", "Removes the slow wander of the pitch inside each note (vibrato stays).", "drift", xazaui::green);
    setupKnob (formant, "FORMANT", "Moves the vocal tract resonances of the edited notes.", "formant", movedColour);
    setupKnob (throat, "THROAT", "Simulated vocal tract length of the edited notes (100 % = unchanged).", "throat", movedColour);
    setupKnob (mix, "MIX", "Edited / original balance (time-aligned).", "mix", xazaui::dim);
    setupKnob (output, "OUTPUT", "Output level.", "output", xazaui::dim);
    if (auto* prm = dynamic_cast<AudioParameterChoice*> (proc.state.getParameter ("inputType"))) inputType.addItemList (prm->choices, 1);
    inputType.setTooltip ("Detection range of the voice (and latency).");
    inputTypeAtt = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (proc.state, "inputType", inputType);
    inputTypeLabel.setText ("INPUT TYPE", dontSendNotification); inputTypeLabel.setFont (FontOptions (11.0f, Font::bold));
    content.addAndMakeVisible (inputType); content.addAndMakeVisible (inputTypeLabel);
    record.setTooltip ("While on and the host plays, the input is captured (and heard unchanged). Turn off to split the take into notes.");
    recordAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.state, "record", record);
    formantLockAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.state, "formantPreserve", formantLock);
    formantLock.setTooltip ("Keeps the formants when a note is moved (off = chipmunk / giant effect).");
    follow.setToggleState (true, dontSendNotification);
    follow.onClick = [this] { view.follow = follow.getToggleState(); };
    follow.setTooltip ("Scroll with the host playhead.");
    for (auto* b : { &record, &formantLock, &follow }) content.addAndMakeVisible (*b);
    snap.onClick = [this] { editSelected ([] (Note& n) { n.shift = std::round (n.center) - n.center; }); };
    resetSel.onClick = [this] { editSelected ([] (Note& n) { n.shift = 0.0f; n.drift = -1.0f; }); };
    selectAll.onClick = [this] { for (auto& n : proc.notes) n.selected = true; view.repaint(); };
    redetect.onClick = [this] { proc.redetect(); view.repaint(); };
    clearTake.onClick = [this] { proc.clearTake(); view.repaint(); };
    fit.onClick = [this] { view.fitToTake(); view.follow = false; follow.setToggleState (false, dontSendNotification); };
    snap.setTooltip ("Puts the selected notes exactly on their nearest semitone.");
    resetSel.setTooltip ("Removes your edits from the selected notes (double click does it for one note).");
    redetect.setTooltip ("Splits the take into notes again (your moves are kept).");
    clearTake.setTooltip ("Forgets the captured take and all edits.");
    for (auto* b : { &snap, &resetSel, &selectAll, &redetect, &clearTake, &fit })
    {
        b->setColour (TextButton::buttonColourId, xazaui::panel);
        b->setColour (TextButton::textColourOffId, xazaui::text);
        content.addAndMakeVisible (*b);
    }
    int id = 1;
    for (const auto& fp : NoteEditorProcessor::factoryPresets()) presets.addItem (fp.name, id++);
    presets.setTextWhenNothingSelected ("Factory presets");
    presets.onChange = [this] { proc.applyFactoryPreset (presets.getSelectedId() - 1); };
    content.addAndMakeVisible (presets);
    setResizable (true, true);
    setResizeLimits (designW * 6 / 10, designH * 6 / 10, designW * 2, designH * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) designW / designH);
    setSize (designW, designH);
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
    k.label.setFont (FontOptions (11.0f, Font::bold));
    k.attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.state, paramId, k.slider);
    content.addAndMakeVisible (k.slider);
    content.addAndMakeVisible (k.label);
}

void NoteEditorEditor::resized()
{
    content.setBounds (0, 0, designW, designH);
    content.setTransform (AffineTransform::scale ((float) getWidth() / designW, (float) getHeight() / designH));
    auto header = Rectangle<int> (0, 0, designW, 56).reduced (16, 12);
    presets.setBounds (header.removeFromRight (200));
    header.removeFromRight (16);
    record.setBounds (header.removeFromRight (110));
    header.removeFromRight (8);
    follow.setBounds (header.removeFromRight (90));
    header.removeFromRight (8);
    fit.setBounds (header.removeFromRight (60));
    auto body = Rectangle<int> (0, 56, designW, designH - 56).reduced (16, 10);
    auto bottom = body.removeFromBottom (170);
    body.removeFromBottom (8);
    view.setBounds (body);
    corrArea = bottom.removeFromLeft (300); bottom.removeFromLeft (10);
    voiceArea = bottom.removeFromLeft (300); bottom.removeFromLeft (10);
    takeArea = bottom.removeFromLeft (310); bottom.removeFromLeft (10);
    infoArea = bottom;
    auto place = [] (Knob& k, Rectangle<int> r) { r = r.reduced (2, 0); k.label.setBounds (r.removeFromTop (14)); k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, juce::jmin (70, r.getWidth()), 18); k.slider.setBounds (r); };
    auto a = corrArea.reduced (6, 6); a.removeFromTop (20);
    place (centreK, a.removeFromLeft (a.getWidth() / 2)); place (driftK, a);
    auto v = voiceArea.reduced (6, 6); v.removeFromTop (20);
    auto fl = v.removeFromBottom (28).reduced (50, 0); formantLock.setBounds (fl); v.removeFromBottom (4);
    const int wv = v.getWidth() / 4;
    place (formant, v.removeFromLeft (wv)); place (throat, v.removeFromLeft (wv)); place (mix, v.removeFromLeft (wv)); place (output, v);
    auto t = takeArea.reduced (10, 8); t.removeFromTop (22);
    auto row = [&t] { auto r = t.removeFromTop (30); t.removeFromTop (6); return r; };
    auto r1 = row(); snap.setBounds (r1.removeFromLeft (r1.getWidth() / 2 - 3)); r1.removeFromLeft (6); resetSel.setBounds (r1);
    auto r2 = row(); selectAll.setBounds (r2.removeFromLeft (r2.getWidth() / 2 - 3)); r2.removeFromLeft (6); redetect.setBounds (r2);
    auto r3 = row(); clearTake.setBounds (r3.removeFromLeft (r3.getWidth() / 2 - 3));
    auto in = infoArea.reduced (10, 8); in.removeFromTop (22);
    inputTypeLabel.setBounds (in.removeFromTop (14)); inputType.setBounds (in.removeFromTop (26).removeFromLeft (180));
}

void NoteEditorEditor::timerCallback()
{
    if (view.follow && proc.hostIsPlaying()) view.followPlayhead (proc.playheadSeconds());
    view.repaint();
    repaint (infoArea);
}

void NoteEditorEditor::paint (Graphics& g)
{
    using namespace xazaui;
    g.fillAll (background);
    g.addTransform (content.getTransform());
    g.setColour (text); g.setFont (FontOptions (19.0f, Font::bold));
    g.drawText ("XAZA NOTE EDITOR", 16, 8, 340, 24, Justification::centredLeft);
    g.setColour (green); g.setFont (FontOptions (10.0f));
    g.drawText ("XAZAINSPAIN AUDIO TECHNOLOGIES", 16, 30, 300, 14, Justification::centredLeft);
    g.setColour (panelEdge); g.drawHorizontalLine (56, 0.0f, (float) designW);
    const std::pair<Rectangle<int>, const char*> groups[] = { { corrArea, "CORRECTION (ALL NOTES)" }, { voiceArea, "VOICE / OUTPUT" }, { takeArea, "NOTES" }, { infoArea, "INFO" } };
    const Colour gc[] = { green, movedColour, noteColour, dim };
    int i = 0;
    for (const auto& [a, name] : groups)
    {
        g.setColour (panel); g.fillRoundedRectangle (a.toFloat(), 4.0f);
        g.setColour (gc[i].withAlpha (0.6f)); g.drawRoundedRectangle (a.toFloat(), 4.0f, 1.0f);
        g.setColour (gc[i]); g.setFont (FontOptions (11.0f, Font::bold));
        g.drawText (name, a.reduced (10, 6).removeFromTop (14), Justification::centredLeft);
        ++i;
    }
    auto s = infoArea.reduced (10, 8); s.removeFromTop (22 + 14 + 26 + 8);
    int sel = 0; const Note* one = nullptr;
    for (const auto& n : proc.notes) if (n.selected) { ++sel; one = &n; }
    const auto m = proc.macros();
    g.setFont (FontOptions (13.0f));
    auto line = [&] (const String& txt, Colour c) { g.setColour (c); g.drawText (txt, s.removeFromTop (20), Justification::centredLeft); };
    line (String ((int) proc.notes.size()) + " notes, take " + String (proc.track().numFrames() * frameSec, 1) + " s, latency " + String (proc.latencySamples()) + " smp", text);
    if (sel == 1 && one != nullptr)
    {
        const float fc = finalCenter (*one, m);
        line ("Selected: sung " + noteName (one->center) + " " + String (roundToInt ((one->center - std::round (one->center)) * 100.0f)) + " ct -> "
              + noteName (fc) + " " + String (roundToInt ((fc - std::round (fc)) * 100.0f)) + " ct", movedColour);
    }
    else line (sel > 1 ? String (sel) + " notes selected" : String ("Click a note to select it; drag up/down to move it."), dim);
    if (proc.isRecording()) line ("RECORDING: play the host to capture the take", red);
}
