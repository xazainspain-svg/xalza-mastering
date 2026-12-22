#include "PluginEditor.h"

using namespace juce;


namespace
{
using namespace xaza::vmt;
const juce::Colour guideColour (xazaui::serDim), dubColour (xazaui::serA), offsetColour (xazaui::serB), pitchColour (xazaui::serC), levelColour (xazaui::serD);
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
    XAZA_SCREEN;
    const auto all = getLocalBounds().toFloat();
    screenBox (g, all);
    g.setColour (dim); g.setFont (xazaui::uiFont (11.0f, Font::bold));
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
    xazaui::screenFill (g, envArea); g.fillRect (offArea); g.fillRect (pitchArea); g.fillRect (levelArea);

    // time grid
    const double step = viewSeconds > 120 ? 30.0 : viewSeconds > 40 ? 10.0 : viewSeconds > 12 ? 2.0 : viewSeconds > 4 ? 1.0 : 0.25;
    g.setFont (xazaui::uiFont (10.0f));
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
    g.setFont (xazaui::uiFont (10.0f));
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
        xazaui::strokeTrace (g, alignedP, green, 1.6f);
        if (r.valid())
        {
            g.setColour (offsetColour); g.strokePath (offP, PathStrokeType (1.6f));
            g.setColour (pitchColour); g.strokePath (pitchP, PathStrokeType (1.4f));
            g.setColour (levelColour); g.strokePath (levelP, PathStrokeType (1.4f));
        }
    }
    else
    {
        g.setColour (dim); g.setFont (xazaui::uiFont (14.0f));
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
    content.addAndMakeVisible (visual);
    content.addAndMakeVisible (assist);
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
    maxShiftLabel.setText ("MAX SHIFT", dontSendNotification); maxShiftLabel.setFont (xazaui::uiFont (11.0f, Font::bold));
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
    content.sendLookAndFeelChange();   // value boxes are created before the skin is known
    setResizable (true, true);
    setResizeLimits (fullW * 6 / 10, fullH * 6 / 10, fullW * 2, fullH * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) fullW / fullH);
    setSize (fullW, fullH);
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
    k.label.setFont (xazaui::uiFont (11.0f, Font::bold));
    k.attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.state, paramId, k.slider);
    content.addAndMakeVisible (k.slider);
    content.addAndMakeVisible (k.label);
}

void VocalMatcherEditor::resized()
{
    content.setBounds (0, 0, fullW, fullH);
    assist.setBounds ({});   // not part of the arrangement
    content.setTransform (AffineTransform::scale ((float) getWidth() / fullW, (float) getHeight() / fullH));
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
    visual.place (content, Rectangle<int> (0, 56, designW, designH - 56).reduced (16, 10), { &alignArea, &outArea, &takeArea, &infoArea });
    assist.place (16, fullH - assist.height, fullW - 32);
}

void VocalMatcherEditor::timerCallback()
{
    if (view.follow && proc.hostIsPlaying()) view.followPlayhead (proc.playheadSeconds());
    view.repaint();
    repaint (infoArea.transformedBy (content.getTransform()));
}

void VocalMatcherEditor::paint (Graphics& g)
{
    using namespace xazaui;
    g.addTransform (content.getTransform());
    lnf.paintFace (g, content, fullW, fullH);
    const std::pair<Rectangle<int>, const char*> groups[] = { { alignArea, "MATCH" }, { outArea, "OUTPUT" }, { takeArea, "TAKE" }, { infoArea, "INFO" } };
    int i = 0;
    for (const auto& [a, name] : groups)
    {
        panelBox (g, a, name, i);
        ++i;
    }
    auto s = infoArea.reduced (10, 8); s.removeFromTop (24);
    g.setFont (xazaui::uiFont (13.0f));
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
