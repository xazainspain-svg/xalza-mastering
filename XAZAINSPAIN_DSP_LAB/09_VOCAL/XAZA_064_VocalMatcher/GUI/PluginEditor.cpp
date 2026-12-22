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
using namespace xaza::vmt;
const juce::Colour guideColour (0xff8a939b), dubColour (0xffe0b341), offsetColour (0xff4fb3e8), pitchColour (0xffb98cf0), levelColour (0xffe07a4b);
}

using namespace juce;

float AlignView::xOf (double s) const { const auto p = plotArea(); return p.getX() + (float) ((s - viewStart) / viewSeconds) * p.getWidth(); }
double AlignView::secondsAt (float x) const { const auto p = plotArea(); return viewStart + (x - p.getX()) / p.getWidth() * viewSeconds; }

void AlignView::followPlayhead (double t)
{
    if (t < viewStart || t > viewStart + viewSeconds * 0.9) viewStart = jmax (0.0, t - viewSeconds * 0.1);
}

void AlignView::fitToTake()
{
    const auto& c = proc.capture();
    if (c.empty()) return;
    viewStart = jmax (0.0, c.first.load() / kFps - 0.3);
    viewSeconds = jlimit (1.0, 1200.0, c.last.load() / kFps + 0.3 - viewStart);
    repaint();
}

void AlignView::mouseDown (const MouseEvent&) { panStart = viewStart; follow = false; }
void AlignView::mouseDrag (const MouseEvent& e)
{
    viewStart = jmax (0.0, panStart - e.getDistanceFromDragStartX() / plotArea().getWidth() * viewSeconds);
    repaint();
}
void AlignView::mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& w)
{
    if (e.mods.isCommandDown() || e.mods.isCtrlDown())
    {
        const double at = secondsAt (e.position.x), z = std::exp (-w.deltaY * 1.5);
        viewSeconds = jlimit (0.5, 1200.0, viewSeconds * z);
        viewStart = jmax (0.0, at - (at - viewStart) * z);
    }
    else viewStart = jmax (0.0, viewStart - (w.deltaY + w.deltaX) * viewSeconds * 0.3);
    follow = false;
    repaint();
}

void AlignView::paint (Graphics& g)
{
    using namespace xazaui;
    const auto all = getLocalBounds().toFloat();
    g.setColour (panel); g.fillRoundedRectangle (all, 4.0f);
    g.setColour (panelEdge); g.drawRoundedRectangle (all, 4.0f, 1.0f);
    g.setColour (dim); g.setFont (FontOptions (11.0f, Font::bold));
    g.drawText ("TAKE", all.reduced (12.0f, 8.0f).removeFromTop (16).toNearestInt(), Justification::centredLeft);
    const std::pair<Colour, const char*> legend[] = { { guideColour, "GUIDE" }, { dubColour, "DUB (BEFORE)" }, { green, "DUB (ALIGNED)" }, { offsetColour, "TIMING" }, { pitchColour, "PITCH" }, { levelColour, "LEVEL" } };
    float lx = all.getRight() - 12 - 6 * 100.0f;
    for (const auto& [col, name] : legend)
    {
        g.setColour (col); g.fillRect (lx, all.getY() + 15.0f, 14.0f, 3.0f);
        g.setColour (dim); g.drawText (name, (int) lx + 18, (int) all.getY() + 8, 90, 16, Justification::centredLeft);
        lx += 100.0f;
    }

    const auto p = plotArea();
    auto lanes = p;
    const auto envArea = lanes.removeFromTop (p.getHeight() * 0.46f);
    lanes.removeFromTop (8.0f);
    const float lh = (lanes.getHeight() - 16.0f) / 3.0f;
    const auto offArea = lanes.removeFromTop (lh); lanes.removeFromTop (8.0f);
    const auto pitchArea = lanes.removeFromTop (lh); lanes.removeFromTop (8.0f);
    const auto levelArea = lanes;
    g.setColour (background); g.fillRect (envArea); g.fillRect (offArea); g.fillRect (pitchArea); g.fillRect (levelArea);

    // time grid
    const double step = viewSeconds > 120 ? 30.0 : viewSeconds > 40 ? 10.0 : viewSeconds > 12 ? 2.0 : viewSeconds > 4 ? 1.0 : 0.25;
    g.setFont (FontOptions (10.0f));
    for (double t = std::ceil (viewStart / step) * step; t < viewStart + viewSeconds; t += step)
    {
        const float x = xOf (t);
        g.setColour (panelEdge); g.drawVerticalLine ((int) x, envArea.getY(), levelArea.getBottom());
        g.setColour (dim); g.drawText (String (t, step < 1 ? 2 : 0) + " s", (int) x + 3, (int) levelArea.getBottom(), 60, 14, Justification::centredLeft);
    }

    const auto& c = proc.capture();
    const auto& r = proc.result();
    const int f0 = c.first.load(), f1 = c.last.load();
    const float shiftMs = (float) kMaxShiftChoicesMs[jlimit (0, 2, (int) proc.state.getRawParameterValue ("maxShift")->load())];
    // lane axes: timing (ms), pitch (cents), level (dB)
    g.setFont (FontOptions (10.0f));
    auto axis = [&] (Rectangle<float> a, float range, const String& unit)
    {
        for (float v : { -range, 0.0f, range })
        {
            const float y = a.getCentreY() - v / range * a.getHeight() * 0.45f;
            g.setColour (v == 0.0f ? panelEdge.brighter (0.3f) : panelEdge); g.drawHorizontalLine ((int) y, a.getX(), a.getRight());
            g.setColour (dim); g.drawText ((v > 0 ? "+" : "") + String ((int) v) + (v == 0.0f ? unit : String()), (int) p.getX() - 50, (int) y - 7, 46, 14, Justification::centredRight);
        }
    };
    const float pitchRange = 100.0f, levelRange = 12.0f;
    axis (offArea, shiftMs, " ms"); axis (pitchArea, pitchRange, " ct"); axis (levelArea, levelRange, " dB");
    g.drawText ("level", (int) p.getX() - 44, (int) envArea.getY(), 40, 12, Justification::centredRight);

    if (f0 >= 0 && f1 > f0)
    {
        float peak = -200.0f;
        for (int f = f0; f <= f1; ++f) peak = jmax (peak, c.level (c.guide, f), c.level (c.dub, f));
        auto norm = [peak] (float db) { return jlimit (0.0f, 1.0f, (db - peak + 60.0f) / 60.0f); };
        auto at = [&r] (const std::vector<float>& v, int f) { const int i = f - r.f0; return r.valid() && i >= 0 && i < (int) v.size() ? v[(size_t) i] : 0.0f; };
        auto offAt = [&] (int f) { return at (r.offset, f); };
        Path guideP, dubP, alignedP, offP, pitchP, levelP;
        const float cy = envArea.getCentreY(), hh = envArea.getHeight() * 0.48f;
        bool started = false;
        std::vector<float> top;
        for (float x = p.getX(); x < p.getRight(); x += 1.0f)
        {
            const int fa = (int) std::floor (secondsAt (x) * kFps), fb = jmax (fa, (int) std::floor (secondsAt (x + 1.0f) * kFps));
            if (fb < f0 || fa > f1) { started = false; continue; }
            float gv = 0, dv = 0, av = 0, ov = 0, pv = 0, lv = 0; int n = 0;
            for (int f = jmax (fa, f0); f <= jmin (fb, f1); ++f)
            {
                gv = jmax (gv, norm (c.level (c.guide, f)));
                dv = jmax (dv, norm (c.level (c.dub, f)));
                const float off = offAt (f);
                const int fd = jlimit (f0, f1, (int) std::lround (f + off));
                av = jmax (av, norm (c.level (c.dub, fd)));
                ov += off; pv += at (r.pitch, f); lv += at (r.gain, f); ++n;
            }
            if (n == 0) continue;
            ov /= (float) n; pv /= (float) n; lv /= (float) n;
            auto ly = [] (Rectangle<float> a, float v, float range) { return a.getCentreY() - jlimit (-1.05f, 1.05f, v / range) * a.getHeight() * 0.45f; };
            const float oy = ly (offArea, ov * 10.0f, shiftMs), py = ly (pitchArea, pv * 100.0f, pitchRange), gy = ly (levelArea, lv, levelRange);
            if (! started) { dubP.startNewSubPath (x, cy - dv * hh); alignedP.startNewSubPath (x, cy - av * hh); offP.startNewSubPath (x, oy); pitchP.startNewSubPath (x, py); levelP.startNewSubPath (x, gy); started = true; }
            else { dubP.lineTo (x, cy - dv * hh); alignedP.lineTo (x, cy - av * hh); offP.lineTo (x, oy); pitchP.lineTo (x, py); levelP.lineTo (x, gy); }
            g.setColour (guideColour.withAlpha (0.45f)); g.drawVerticalLine ((int) x, cy - gv * hh, cy + gv * hh);
            g.setColour (green.withAlpha (0.55f)); g.drawVerticalLine ((int) x, cy, cy + av * hh);
        }
        g.setColour (dubColour); g.strokePath (dubP, PathStrokeType (1.2f));
        g.setColour (green); g.strokePath (alignedP, PathStrokeType (1.6f));
        if (r.valid())
        {
            g.setColour (offsetColour); g.strokePath (offP, PathStrokeType (1.6f));
            g.setColour (pitchColour); g.strokePath (pitchP, PathStrokeType (1.4f));
            g.setColour (levelColour); g.strokePath (levelP, PathStrokeType (1.4f));
        }
    }
    else
    {
        g.setColour (dim); g.setFont (FontOptions (14.0f));
        g.drawText ("Route the guide vocal to the sidechain, switch CAPTURE on and play the section in the host.", envArea.toNearestInt(), Justification::centred);
    }
    if (proc.hostIsPlaying())
    {
        const float x = xOf (proc.playheadSeconds());
        if (x >= p.getX() && x <= p.getRight()) { g.setColour (text.withAlpha (0.8f)); g.drawVerticalLine ((int) x, envArea.getY(), levelArea.getBottom()); }
    }
}

VocalMatcherEditor::VocalMatcherEditor (VocalMatcherProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);
    content.addAndMakeVisible (view);
    setupKnob (amount, "TIMING", "How much of the guide's timing is applied to the dub (0 % = timing unchanged).", "amount", xazaui::green);
    setupKnob (pitchK, "PITCH", "How much of the guide's pitch is applied to the dub.", "pitch", pitchColour);
    setupKnob (detailK, "PITCH DETAIL", "0 % = only the note-level pitch difference; 100 % = the guide's full pitch curve (vibrato, slides).", "detail", pitchColour);
    setupKnob (levelK, "LEVEL", "How much of the guide's level contour is applied (the dub keeps its overall level).", "level", levelColour);
    setupKnob (smoothing, "SMOOTHING", "Length over which the timing map is smoothed: short = tight, long = natural.", "smoothing", xazaui::green);
    setupKnob (output, "OUTPUT", "Output level.", "output", xazaui::dim);
    if (auto* prm = dynamic_cast<AudioParameterChoice*> (proc.state.getParameter ("maxShift"))) maxShift.addItemList (prm->choices, 1);
    maxShift.setTooltip ("Largest timing difference that is corrected. Also sets the plug-in latency.");
    maxShiftAtt = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (proc.state, "maxShift", maxShift);
    maxShiftLabel.setText ("MAX SHIFT", dontSendNotification); maxShiftLabel.setFont (FontOptions (11.0f, Font::bold));
    maxShiftLabel.setJustificationType (Justification::centred);
    content.addAndMakeVisible (maxShift); content.addAndMakeVisible (maxShiftLabel);
    captureB.setTooltip ("While on and the host plays, the guide (sidechain) and this track are analysed; the dub is heard unchanged. Turn off to align.");
    captureAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.state, "capture", captureB);
    follow.setToggleState (true, dontSendNotification);
    follow.onClick = [this] { view.follow = follow.getToggleState(); };
    follow.setTooltip ("Scroll with the host playhead.");
    for (auto* b : { &captureB, &follow }) content.addAndMakeVisible (*b);
    realign.onClick = [this] { proc.realign(); };
    clearTake.onClick = [this] { proc.clearTake(); view.repaint(); };
    fit.onClick = [this] { view.fitToTake(); view.follow = false; follow.setToggleState (false, dontSendNotification); };
    realign.setTooltip ("Computes the timing map again from the captured take.");
    clearTake.setTooltip ("Forgets the captured take and the timing map (the dub plays unchanged).");
    for (auto* b : { &realign, &clearTake, &fit })
    {
        b->setColour (TextButton::buttonColourId, xazaui::panel);
        b->setColour (TextButton::textColourOffId, xazaui::text);
        content.addAndMakeVisible (*b);
    }
    int id = 1;
    for (const auto& fp : VocalMatcherProcessor::factoryPresets()) presets.addItem (fp.name, id++);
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

VocalMatcherEditor::~VocalMatcherEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void VocalMatcherEditor::setupKnob (Knob& k, const char* name, const char* tip, const String& paramId, Colour c)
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

void VocalMatcherEditor::resized()
{
    content.setBounds (0, 0, designW, designH);
    content.setTransform (AffineTransform::scale ((float) getWidth() / designW, (float) getHeight() / designH));
    auto header = Rectangle<int> (0, 0, designW, 56).reduced (16, 12);
    presets.setBounds (header.removeFromRight (200));
    header.removeFromRight (16);
    captureB.setBounds (header.removeFromRight (110));
    header.removeFromRight (8);
    follow.setBounds (header.removeFromRight (90));
    header.removeFromRight (8);
    fit.setBounds (header.removeFromRight (60));
    auto body = Rectangle<int> (0, 56, designW, designH - 56).reduced (16, 10);
    auto bottom = body.removeFromBottom (170);
    body.removeFromBottom (8);
    view.setBounds (body);
    alignArea = bottom.removeFromLeft (620); bottom.removeFromLeft (10);
    outArea = bottom.removeFromLeft (110); bottom.removeFromLeft (10);
    takeArea = bottom.removeFromLeft (160); bottom.removeFromLeft (10);
    infoArea = bottom;
    auto place = [] (Knob& k, Rectangle<int> r) { r = r.reduced (2, 0); k.label.setBounds (r.removeFromTop (14)); k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, juce::jmin (70, r.getWidth()), 18); k.slider.setBounds (r); };
    auto a = alignArea.reduced (6, 6); a.removeFromTop (20);
    const int w3 = a.getWidth() / 6;
    place (amount, a.removeFromLeft (w3)); place (pitchK, a.removeFromLeft (w3)); place (detailK, a.removeFromLeft (w3)); place (levelK, a.removeFromLeft (w3)); place (smoothing, a.removeFromLeft (w3));
    auto ms = a.reduced (8, 0); maxShiftLabel.setBounds (ms.removeFromTop (14)); ms.removeFromTop (30); maxShift.setBounds (ms.removeFromTop (26));
    auto o = outArea.reduced (6, 6); o.removeFromTop (20); place (output, o);
    auto t = takeArea.reduced (10, 8); t.removeFromTop (26);
    realign.setBounds (t.removeFromTop (34)); t.removeFromTop (10); clearTake.setBounds (t.removeFromTop (34));
}

void VocalMatcherEditor::timerCallback()
{
    if (view.follow && proc.hostIsPlaying()) view.followPlayhead (proc.playheadSeconds());
    view.repaint();
    repaint (infoArea);
}

void VocalMatcherEditor::paint (Graphics& g)
{
    using namespace xazaui;
    g.fillAll (background);
    g.addTransform (content.getTransform());
    g.setColour (text); g.setFont (FontOptions (19.0f, Font::bold));
    g.drawText ("XAZA VOCAL MATCHER", 16, 8, 340, 24, Justification::centredLeft);
    g.setColour (green); g.setFont (FontOptions (10.0f));
    g.drawText ("XAZAINSPAIN AUDIO TECHNOLOGIES", 16, 30, 300, 14, Justification::centredLeft);
    g.setColour (panelEdge); g.drawHorizontalLine (56, 0.0f, (float) designW);
    const std::pair<Rectangle<int>, const char*> groups[] = { { alignArea, "MATCH" }, { outArea, "OUTPUT" }, { takeArea, "TAKE" }, { infoArea, "INFO" } };
    const Colour gc[] = { green, dim, dubColour, dim };
    int i = 0;
    for (const auto& [a, name] : groups)
    {
        g.setColour (panel); g.fillRoundedRectangle (a.toFloat(), 4.0f);
        g.setColour (gc[i].withAlpha (0.6f)); g.drawRoundedRectangle (a.toFloat(), 4.0f, 1.0f);
        g.setColour (gc[i]); g.setFont (FontOptions (11.0f, Font::bold));
        g.drawText (name, a.reduced (10, 6).removeFromTop (14), Justification::centredLeft);
        ++i;
    }
    auto s = infoArea.reduced (10, 8); s.removeFromTop (24);
    g.setFont (FontOptions (13.0f));
    auto line = [&] (const String& txt, Colour c) { g.setColour (c); g.drawText (txt, s.removeFromTop (22), Justification::centredLeft); };
    const auto& c = proc.capture();
    const auto& r = proc.result();
    if (proc.guideHasSignal()) line ("Guide: signal on the sidechain", green);
    else line (c.empty() ? String ("Guide: no sidechain signal") : String ("Guide: silent (take captured)"), c.empty() ? warn : dim);
    if (c.empty()) line ("No take captured yet", dim);
    else line ("Take " + String ((c.last.load() - c.first.load() + 1) / kFps, 1) + " s", text);
    if (r.valid())
    {
        line ("Timing: mean " + String (r.meanAbsMs, 1) + " ms, max " + String (roundToInt (r.maxAbsMs)) + " ms", text);
        line ("Pitch: mean " + String (roundToInt (r.meanAbsCents)) + " ct   Level: mean " + String (r.meanAbsDb, 1) + " dB", text);
    }
    line ("Latency " + String (proc.latencySamples()) + " samples", dim);
    if (proc.isCapturing()) line ("CAPTURING: play the section in the host", red);
}
