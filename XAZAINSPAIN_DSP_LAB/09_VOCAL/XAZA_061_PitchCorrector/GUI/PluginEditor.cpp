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
using namespace xaza::ptc;
const juce::Colour inColour (0xff8a939b), targetColour (0xffe0b341), vibColour (0xff4fb3e8);
juce::String noteName (float midi)
{
    if (midi < 0.0f) return "--";
    const int n = (int) std::lround (midi);
    return PitchCorrectorProcessor::noteNames()[((n % 12) + 12) % 12] + juce::String (n / 12 - 1);
}
}

using namespace juce;

void PitchView::paint (Graphics& g)
{
    using namespace xazaui;
    const auto all = getLocalBounds().toFloat();
    g.setColour (panel); g.fillRoundedRectangle (all, 4.0f);
    g.setColour (panelEdge); g.drawRoundedRectangle (all, 4.0f, 1.0f);
    auto area = all.reduced (12.0f, 8.0f);
    auto title = area.removeFromTop (16);
    g.setColour (dim); g.setFont (FontOptions (11.0f, Font::bold));
    g.drawText ("PITCH (last 4 s)", title.toNearestInt(), Justification::centredLeft);
    const std::pair<Colour, const char*> legend[] = { { inColour, "INPUT" }, { green, "OUTPUT" }, { targetColour, "TARGET" } };
    float lx = title.getRight() - 3 * 90.0f;
    for (const auto& [col, name] : legend)
    {
        g.setColour (col); g.fillRect (lx, title.getCentreY() - 1.0f, 14.0f, 3.0f);
        g.setColour (dim); g.drawText (name, (int) lx + 18, (int) title.getY(), 70, 16, Justification::centredLeft);
        lx += 90.0f;
    }
    auto plot = area.withTrimmedLeft (36.0f).withTrimmedTop (4.0f);
    g.setColour (background); g.fillRect (plot);
    // follow the voice: centre on the mean output of voiced frames
    float sum = 0; int cnt = 0;
    for (const auto& f : hist) if (f.voiced) { sum += f.outMidi; ++cnt; }
    if (cnt > 20) centre += 0.15f * (sum / cnt - centre);
    const float semis = 14.0f;
    auto y = [&] (float m) { return plot.getCentreY() - (m - centre) * plot.getHeight() / semis; };
    const auto mask = proc.currentMask();
    g.setFont (FontOptions (10.0f));
    for (int m = (int) std::floor (centre - semis / 2) - 1; m <= (int) std::ceil (centre + semis / 2) + 1; ++m)
    {
        const float yc = y ((float) m), h = plot.getHeight() / semis;
        if (yc < plot.getY() - h || yc > plot.getBottom() + h) continue;
        const bool inScale = (mask >> (((m % 12) + 12) % 12)) & 1;
        if (inScale) { g.setColour (panel.withAlpha (0.55f)); g.fillRect (Rectangle<float> (plot.getX(), yc - h * 0.5f, plot.getWidth(), h).getIntersection (plot)); }
        g.setColour (panelEdge); g.drawHorizontalLine ((int) (yc + h * 0.5f), plot.getX(), plot.getRight());
        if (yc > plot.getY() + 4 && yc < plot.getBottom() - 4)
        {
            g.setColour (inScale ? text.withAlpha (0.8f) : dim.withAlpha (0.5f));
            g.drawText (noteName ((float) m), (int) plot.getX() - 36, (int) yc - 6, 32, 12, Justification::centredRight);
        }
    }
    g.saveState(); g.reduceClipRegion (plot.toNearestInt());
    auto trace = [&] (auto get, Colour col, float w)
    {
        Path p; bool started = false;
        for (int i = 0; i < histLen; ++i)
        {
            const auto& f = hist[(size_t) ((pos + i) % histLen)];
            const float v = get (f);
            if (! f.voiced || v < 0.0f) { started = false; continue; }
            const float x = plot.getX() + plot.getWidth() * (float) i / (float) (histLen - 1);
            if (! started) { p.startNewSubPath (x, y (v)); started = true; } else p.lineTo (x, y (v));
        }
        g.setColour (col); g.strokePath (p, PathStrokeType (w));
    };
    trace ([] (const DisplayFrame& f) { return f.target; }, targetColour.withAlpha (0.5f), 5.0f);
    trace ([] (const DisplayFrame& f) { return f.inMidi; }, inColour, 1.4f);
    trace ([] (const DisplayFrame& f) { return f.outMidi; }, green, 2.0f);
    g.restoreState();
}

namespace
{
/** Key rectangle of pitch class i: white keys share the lower row, black keys sit between them in the upper row. */
juce::Rectangle<float> keyRect (int i, float w, float h)
{
    static const int whiteIndex[12] = { 0, -1, 1, -1, 2, 3, -1, 4, -1, 5, -1, 6 };
    const float kw = w / 7.0f;
    if (whiteIndex[i] >= 0) return { whiteIndex[i] * kw, h * 0.5f, kw, h * 0.5f };
    const int left = whiteIndex[i - 1];
    return { (left + 0.5f) * kw + kw * 0.1f, 0.0f, kw * 0.8f, h * 0.5f };
}
}

void NoteStrip::paint (Graphics& g)
{
    using namespace xazaui;
    const auto mask = proc.currentMask();
    for (int i = 0; i < 12; ++i)
    {
        auto r = keyRect (i, (float) getWidth(), (float) getHeight()).reduced (2.0f);
        const bool on = (mask >> i) & 1;
        g.setColour (on ? (i == current ? green : greenDim) : panel); g.fillRoundedRectangle (r, 3.0f);
        g.setColour (i == current ? green : panelEdge); g.drawRoundedRectangle (r, 3.0f, 1.0f);
        g.setColour (on ? text : dim); g.setFont (FontOptions (11.0f, Font::bold));
        g.drawText (PitchCorrectorProcessor::noteNames()[i], r, Justification::centred);
    }
}

void NoteStrip::mouseDown (const MouseEvent& e)
{
    int i = -1;
    for (int k = 0; k < 12 && i < 0; ++k)
        if (keyRect (k, (float) getWidth(), (float) getHeight()).contains (e.position)) i = k;
    if (i < 0) return;
    const auto mask = proc.currentMask();
    auto set = [this] (const String& id, float v) { if (auto* p = proc.state.getParameter (id)) p->setValueNotifyingHost (p->convertTo0to1 (v)); };
    for (int k = 0; k < 12; ++k) set ("n" + String (k), ((mask >> k) & 1) ? 1.0f : 0.0f);   // start from the scale shown
    set ("n" + String (i), ((mask >> i) & 1) ? 0.0f : 1.0f);
    set ("scale", (float) customScale);
    repaint();
}

PitchCorrectorEditor::PitchCorrectorEditor (PitchCorrectorProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);
    content.addAndMakeVisible (view);
    content.addAndMakeVisible (notes);
    notes.setTooltip ("Notes of the scale. Click a note to remove or add it (switches the scale to Custom).");
    setupChoice (inputType, "INPUT TYPE", "Detection range of the voice. Lower ranges need more latency (2 periods of the lowest note).", "inputType");
    setupChoice (key, "KEY", "Key of the scale.", "key");
    setupChoice (scale, "SCALE", "Notes the voice is corrected to. Chromatic = every semitone.", "scale");
    setupChoice (midiMode, "MIDI TARGET", "Target Notes: nearest held MIDI note class. Target Exact: the held note in its own octave.", "midiMode");
    setupKnob (a4, "A4", "Reference tuning.", "a4", xazaui::dim);
    setupKnob (retune, "RETUNE", "How fast the pitch moves to the target note (0 ms = instant, robotic).", "retune", xazaui::green);
    setupKnob (humanize, "HUMANIZE", "Long notes are corrected slowly, short notes fast.", "humanize", xazaui::green);
    setupKnob (flex, "FLEX", "Leaves expressive bends that are far from the note alone.", "flex", xazaui::green);
    setupKnob (tracking, "TRACKING", "Detector strictness: low = only clear pitch, high = also rough or breathy sounds.", "tracking", xazaui::dim);
    setupToggle (hard, "HARD TUNE", "Jumps straight to the note, ignoring retune (effect sound).", "hard");
    setupKnob (natVib, "NAT. VIBRATO", "Scales the singer's own vibrato (0 % removes it, 100 % keeps it).", "natVib", vibColour);
    setupChoice (vibShape, "SHAPE", "Shape of the created vibrato.", "vibShape");
    setupKnob (vibRate, "RATE", "Created vibrato rate.", "vibRate", vibColour);
    setupKnob (vibDepth, "DEPTH", "Created vibrato depth.", "vibDepth", vibColour);
    setupKnob (vibDelay, "DELAY", "Time from the note start to the created vibrato.", "vibDelay", vibColour);
    setupKnob (vibOnset, "ONSET", "Fade-in time of the created vibrato.", "vibOnset", vibColour);
    setupKnob (transpose, "TRANSPOSE", "Pitch shift in semitones.", "transpose", targetColour);
    setupKnob (fine, "FINE", "Fine pitch shift in cents.", "fine", targetColour);
    setupKnob (formant, "FORMANT", "Moves the vocal tract resonances (voice character) independently of pitch.", "formant", targetColour);
    setupKnob (throat, "THROAT", "Simulated vocal tract length (100 % = unchanged).", "throat", targetColour);
    setupToggle (formantLock, "FORMANT LOCK", "Keeps the formants when the pitch changes (off = chipmunk / giant effect).", "formantPreserve");
    setupKnob (mix, "MIX", "Corrected / original balance (time-aligned).", "mix", xazaui::green);
    setupKnob (output, "OUTPUT", "Output level.", "output", xazaui::dim);
    int id = 1;
    for (const auto& fp : PitchCorrectorProcessor::factoryPresets()) presets.addItem (fp.name, id++);
    presets.setTextWhenNothingSelected ("Factory presets");
    presets.onChange = [this] { proc.applyFactoryPreset (presets.getSelectedId() - 1); };
    content.addAndMakeVisible (presets);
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

void PitchCorrectorEditor::setupKnob (Knob& k, const char* name, const char* tip, const String& paramId, Colour c)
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

void PitchCorrectorEditor::setupChoice (Choice& c, const char* name, const char* tip, const String& paramId)
{
    if (auto* p = dynamic_cast<AudioParameterChoice*> (proc.state.getParameter (paramId))) c.box.addItemList (p->choices, 1);
    c.box.setTooltip (tip);
    c.attachment = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (proc.state, paramId, c.box);
    c.label.setText (name, dontSendNotification);
    c.label.setJustificationType (Justification::centredLeft);
    c.label.setFont (FontOptions (11.0f, Font::bold));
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

void PitchCorrectorEditor::resized()
{
    content.setBounds (0, 0, designW, designH);
    content.setTransform (AffineTransform::scale ((float) getWidth() / designW, (float) getHeight() / designH));
    auto header = Rectangle<int> (0, 0, designW, 56).reduced (16, 12);
    presets.setBounds (header.removeFromRight (200));
    auto body = Rectangle<int> (0, 56, designW, designH - 56).reduced (16, 10);
    tuneArea = body.removeFromLeft (220);
    body.removeFromLeft (12);
    auto bottom = body.removeFromBottom (300);
    body.removeFromBottom (8);
    readArea = body.removeFromRight (150);
    body.removeFromRight (8);
    view.setBounds (body);
    auto row1 = bottom.removeFromTop (146); bottom.removeFromTop (8);
    corrArea = row1.removeFromLeft (row1.getWidth() * 5 / 9); row1.removeFromLeft (10); outArea = row1;
    vibArea = bottom.removeFromLeft (bottom.getWidth() * 5 / 9); bottom.removeFromLeft (10); pitchArea = bottom;

    auto place = [] (Knob& k, Rectangle<int> r) { r = r.reduced (2, 0); k.label.setBounds (r.removeFromTop (14)); k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, juce::jmin (70, r.getWidth()), 18); k.slider.setBounds (r); };
    auto t = tuneArea.reduced (10, 8); t.removeFromTop (22);
    for (auto* c : { &inputType, &key, &scale, &midiMode })
    {
        c->label.setBounds (t.removeFromTop (14)); c->box.setBounds (t.removeFromTop (26)); t.removeFromTop (8);
    }
    notes.setBounds (t.removeFromTop (74).withHeight (70));
    t.removeFromTop (6);
    place (a4, t.removeFromTop (110).withSizeKeepingCentre (110, 110));

    auto a = corrArea.reduced (6, 6); a.removeFromTop (18);
    auto ht = a.removeFromRight (110).reduced (4, 0); ht.removeFromTop (44); hard.button.setBounds (ht.removeFromTop (30));
    const int w = a.getWidth() / 4;
    place (retune, a.removeFromLeft (w)); place (humanize, a.removeFromLeft (w)); place (flex, a.removeFromLeft (w)); place (tracking, a);
    auto o = outArea.reduced (6, 6); o.removeFromTop (18);
    place (mix, o.removeFromLeft (o.getWidth() / 2)); place (output, o);
    auto v = vibArea.reduced (6, 6); v.removeFromTop (18);
    auto vs = v.removeFromRight (100).reduced (4, 0); vs.removeFromTop (30); vibShape.label.setBounds (vs.removeFromTop (14)); vibShape.box.setBounds (vs.removeFromTop (26));
    const int wv = v.getWidth() / 5;
    place (natVib, v.removeFromLeft (wv)); place (vibRate, v.removeFromLeft (wv)); place (vibDepth, v.removeFromLeft (wv)); place (vibDelay, v.removeFromLeft (wv)); place (vibOnset, v);
    auto pp = pitchArea.reduced (6, 6); pp.removeFromTop (18);
    auto fl = pp.removeFromBottom (30).reduced (60, 0); formantLock.button.setBounds (fl);
    const int wp = pp.getWidth() / 4;
    place (transpose, pp.removeFromLeft (wp)); place (fine, pp.removeFromLeft (wp)); place (formant, pp.removeFromLeft (wp)); place (throat, pp);
}

void PitchCorrectorEditor::timerCallback()
{
    proc.popFrames ([this] (const DisplayFrame& f) { view.push (f); });
    const int cur = view.last.voiced && view.last.target >= 0.0f ? ((int) std::lround (view.last.target) % 12 + 12) % 12 : -1;
    if (cur != notes.current) { notes.current = cur; notes.repaint(); }
    view.repaint();
    repaint (readArea);
}

void PitchCorrectorEditor::paint (Graphics& g)
{
    using namespace xazaui;
    g.fillAll (background);
    g.addTransform (content.getTransform());
    g.setColour (text); g.setFont (FontOptions (19.0f, Font::bold));
    g.drawText ("XAZA PITCH CORRECTOR", 16, 8, 340, 24, Justification::centredLeft);
    g.setColour (green); g.setFont (FontOptions (10.0f));
    g.drawText ("XAZAINSPAIN AUDIO TECHNOLOGIES", 16, 30, 300, 14, Justification::centredLeft);
    g.setColour (panelEdge); g.drawHorizontalLine (56, 0.0f, (float) designW);
    const std::pair<Rectangle<int>, const char*> groups[] = { { tuneArea, "TUNING" }, { corrArea, "CORRECTION" }, { outArea, "OUTPUT" },
                                                              { vibArea, "VIBRATO" }, { pitchArea, "PITCH / FORMANT" }, { readArea, "NOW" } };
    const Colour gc[] = { dim, green, dim, vibColour, targetColour, dim };
    int i = 0;
    for (const auto& [a, name] : groups)
    {
        g.setColour (panel); g.fillRoundedRectangle (a.toFloat(), 4.0f);
        g.setColour (gc[i].withAlpha (0.6f)); g.drawRoundedRectangle (a.toFloat(), 4.0f, 1.0f);
        g.setColour (gc[i]); g.setFont (FontOptions (11.0f, Font::bold));
        g.drawText (name, a.reduced (10, 6).removeFromTop (14), Justification::centredLeft);
        ++i;
    }
    auto s = readArea.reduced (10, 8); s.removeFromTop (24);
    const auto& f = view.last;
    auto line = [&] (const String& label, const String& value, Colour c, float size)
    {
        auto r = s.removeFromTop ((int) size + 18);
        g.setColour (dim); g.setFont (FontOptions (10.0f, Font::bold)); g.drawText (label, r.removeFromTop (13), Justification::centredLeft);
        g.setColour (c); g.setFont (FontOptions (size, Font::bold)); g.drawText (value, r, Justification::centredLeft);
    };
    const bool live = f.voiced && f.inMidi >= 0.0f;
    line ("INPUT", live ? noteName (f.inMidi) : String ("--"), inColour, 24.0f);
    line ("DEVIATION", live ? String (roundToInt ((f.inMidi - std::round (f.inMidi)) * 100.0f)) + " ct" : String ("--"), text, 16.0f);
    line ("TARGET", live && f.target >= 0.0f ? noteName (f.target) : String ("--"), targetColour, 24.0f);
    line ("CORRECTION", live ? String (roundToInt (f.correctionCents)) + " ct" : String ("--"), green, 16.0f);
    line ("LATENCY", String (proc.latencySamples()) + " smp", text, 14.0f);
}
