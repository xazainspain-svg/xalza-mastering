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
using namespace xaza::fnl;
const juce::Colour harmEven (0xffe0b341), harmOdd (0xff4fb3e8);
}

using namespace juce;

void CurveView::paint (Graphics& g)
{
    using namespace xazaui;
    const auto all = getLocalBounds().toFloat();
    g.setColour (panel); g.fillRoundedRectangle (all, 4.0f);
    g.setColour (panelEdge); g.drawRoundedRectangle (all, 4.0f, 1.0f);
    const auto p = proc.readParams();
    auto area = all.reduced (14.0f, 12.0f);
    auto left = area.removeFromLeft (area.getWidth() * 0.42f);
    area.removeFromLeft (20.0f);

    // live gain reduction of the limiter and lift of Enhance (both drawn downwards, value printed with its sign)
    const Colour c1 = harmEven, c2 = harmOdd;
    auto& m = proc.meters();
    g.setColour (dim); g.setFont (FontOptions (11.0f, Font::bold));
    g.drawText ("LIMITER GR / ENHANCE LIFT (dB)", left.removeFromTop (16).toNearestInt(), Justification::centredLeft);
    auto meter = left.reduced (4.0f).withTrimmedBottom (16.0f).withTrimmedLeft (24.0f);
    g.setColour (background); g.fillRect (meter);
    auto gy = [&] (double db) { return jmap ((float) jlimit (-12.0, 0.0, db), 0.0f, -12.0f, meter.getY(), meter.getBottom()); };
    g.setFont (FontOptions (10.0f));
    for (double db : { 0.0, -3.0, -6.0, -9.0, -12.0 })
    {
        g.setColour (panelEdge); g.drawHorizontalLine ((int) gy (db), meter.getX(), meter.getRight());
        g.setColour (dim.withAlpha (0.7f)); g.drawText (String ((int) db), (int) meter.getX() - 26, (int) gy (db) - 6, 22, 12, Justification::centredRight);
    }
    const double vals[] = { (double) m.grDb.load(), (double) m.enhanceDb.load() };
    const char* names[] = { "LIMIT", "ENHANCE" };
    const float slot = meter.getWidth() / 2.0f;
    for (int k = 0; k < 2; ++k)
    {
        const float y0 = gy (0.0), y1 = gy (-std::abs (vals[k]));
        auto r = Rectangle<float> (meter.getX() + slot * k + slot * 0.3f, jmin (y0, y1), slot * 0.4f, std::abs (y1 - y0));
        g.setColour ((k == 0 ? c2 : c1).withAlpha (0.85f)); g.fillRect (r);
        g.setColour (dim); g.drawText (String (names[k]) + "  " + String (vals[k], 1), (int) (meter.getX() + slot * k), (int) meter.getBottom() + 2, (int) slot, 12, Justification::centred);
    }

    // history (10 s): short-term loudness and gain reduction
    g.setColour (dim); g.setFont (FontOptions (11.0f, Font::bold));
    g.drawText ("SHORT-TERM LOUDNESS (10 s)   output = amber, GR = blue (dB, lower scale)", area.removeFromTop (16).toNearestInt(), Justification::centredLeft);
    auto plot = area.reduced (34.0f, 4.0f).withTrimmedBottom (14.0f);
    g.setColour (background); g.fillRect (plot);
    auto ly = [&] (double lufs) { return jmap ((float) jlimit (-30.0, 0.0, lufs), 0.0f, -30.0f, plot.getY(), plot.getBottom()); };
    g.setFont (FontOptions (10.0f));
    for (double l : { 0.0, -6.0, -12.0, -18.0, -24.0, -30.0 })
    {
        g.setColour (panelEdge); g.drawHorizontalLine ((int) ly (l), plot.getX(), plot.getRight());
        g.setColour (dim.withAlpha (0.7f)); g.drawText (String ((int) l), (int) plot.getX() - 32, (int) ly (l) - 6, 28, 12, Justification::centredRight);
    }
    for (int k = 0; k < 2; ++k)
    {
        const auto& h = k == 0 ? h1 : h2;
        Path pa; bool started = false;
        for (int i = 0; i < histLen; ++i)
        {
            const float x = plot.getX() + plot.getWidth() * (float) i / (float) (histLen - 1);
            const float v = h[(size_t) ((pos + i) % histLen)];
            float y;
            if (k == 0) y = jmap (jlimit (0.0f, 12.0f, -v), 0.0f, 12.0f, plot.getBottom() - plot.getHeight() * 0.25f, plot.getBottom());
            else { if (v <= -60.0f) { started = false; continue; } y = ly (v); }
            if (! started) { pa.startNewSubPath (x, y); started = true; } else pa.lineTo (x, y);
        }
        g.setColour (k == 0 ? c2 : c1); g.strokePath (pa, PathStrokeType (1.6f));
    }
    g.setColour (dim); g.drawText ("-10 s", (int) plot.getX(), (int) plot.getBottom() + 2, 40, 12, Justification::centredLeft);
    g.drawText ("now", (int) plot.getRight() - 40, (int) plot.getBottom() + 2, 40, 12, Justification::centredRight);
    ignoreUnused (p);
}

FinishLimiterEditor::FinishLimiterEditor (FinishLimiterProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);
    content.addAndMakeVisible (curve);
    setupKnob (input, "INPUT", "Gain into the limiter (0-24 dB).", "input", xazaui::dim);
    setupKnob (release, "RELEASE", "Release of the limiter (5-1000 ms).", "release", harmOdd);
    setupKnob (enhance, "ENHANCE", "Slow upward lift for density: quiet passages are raised more than loud ones (up to +6 dB, 300 ms RMS).", "enhance", harmEven);
    setupKnob (ceiling, "CEILING", "Output ceiling: every sample stays at or below it, dither included (sample peak; use 045 for true peak).", "ceiling", xazaui::green);
    setupKnob (link, "LINK", "Stereo link of the limiter.", "link", xazaui::green);
    wordLength.addItemList ({ "Off", "24 bit", "20 bit", "16 bit" }, 1);
    wordLength.setTooltip ("Output word length with TPDF dither (Off = 32-bit float out).");
    wlAtt = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (proc.state, "wordlength", wordLength);
    content.addAndMakeVisible (wordLength);
    wlLabel.setText ("WORD LENGTH", dontSendNotification); wlLabel.setJustificationType (Justification::centred);
    wlLabel.setFont (FontOptions (11.0f, Font::bold)); content.addAndMakeVisible (wlLabel);
    shaping.setTooltip ("First-order noise shaping: dither noise moved from the low and mid range to the highs.");
    shapingAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.state, "shaping", shaping);
    content.addAndMakeVisible (shaping);
    match.setTooltip ("Listening aid: output lowered by the Input gain, to compare at matched level. The ceiling is not guaranteed while it is on.");
    matchAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.state, "match", match);
    content.addAndMakeVisible (match);
    delta.setTooltip ("Listen to what the maximizer removes.");
    deltaAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.state, "delta", delta);
    content.addAndMakeVisible (delta);
    int id = 1;
    for (const auto& fp : FinishLimiterProcessor::factoryPresets()) presets.addItem (fp.name, id++);
    presets.setTextWhenNothingSelected ("Factory presets");
    presets.onChange = [this] { proc.applyFactoryPreset (presets.getSelectedId() - 1); };
    content.addAndMakeVisible (presets);
    setResizable (true, true);
    setResizeLimits (designW * 6 / 10, designH * 6 / 10, designW * 2, designH * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) designW / designH);
    setSize (designW, designH);
    startTimerHz (30);
}

FinishLimiterEditor::~FinishLimiterEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void FinishLimiterEditor::setupKnob (Knob& k, const char* name, const char* tip, const String& paramId, Colour c)
{
    k.slider.setTextBoxStyle (Slider::TextBoxBelow, false, 74, 18);
    k.slider.setTooltip (tip);
    k.slider.setColour (Slider::rotarySliderFillColourId, c);
    k.label.setText (name, dontSendNotification);
    k.label.setJustificationType (Justification::centred);
    k.label.setFont (FontOptions (11.0f, Font::bold));
    k.attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.state, paramId, k.slider);
    content.addAndMakeVisible (k.slider);
    content.addAndMakeVisible (k.label);
}

void FinishLimiterEditor::resized()
{
    content.setBounds (0, 0, designW, designH);
    content.setTransform (AffineTransform::scale ((float) getWidth() / designW, (float) getHeight() / designH));
    auto header = Rectangle<int> (0, 0, designW, 56).reduced (16, 12);
    presets.setBounds (header.removeFromRight (220));
    auto body = Rectangle<int> (0, 56, designW, designH - 56).reduced (16, 10);
    sideArea = body.removeFromRight (200);
    body.removeFromRight (12);
    auto strip = body.removeFromBottom (150);
    body.removeFromBottom (8);
    curve.setBounds (body);
    harmArea = strip.removeFromLeft ((strip.getWidth() - 10) * 62 / 100); strip.removeFromLeft (10);
    shapeArea = strip;
    auto place = [] (Knob& k, Rectangle<int> r) { r = r.reduced (3, 0); k.label.setBounds (r.removeFromTop (14)); k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, juce::jmin (74, r.getWidth()), 18); k.slider.setBounds (r); };
    {
        auto a = harmArea.reduced (6, 6); a.removeFromTop (18);
        const int w = a.getWidth() / 3;
        place (input, a.removeFromLeft (w)); place (release, a.removeFromLeft (w)); place (enhance, a);
        auto b = shapeArea.reduced (6, 6); b.removeFromTop (18);
        auto sc = b.removeFromLeft (b.getWidth() / 2).reduced (10, 0);
        wlLabel.setBounds (sc.removeFromTop (14)); sc.removeFromTop (10); wordLength.setBounds (sc.removeFromTop (28)); sc.removeFromTop (8); shaping.setBounds (sc.removeFromTop (28));
        auto d = b.reduced (10, 0); d.removeFromTop (24); match.setBounds (d.removeFromTop (28)); d.removeFromTop (8); delta.setBounds (d.removeFromTop (28));
    }
    auto s = sideArea.reduced (10, 8);
    s.removeFromTop (18);
    {
        auto row = s.removeFromTop (96);
        place (ceiling, row.removeFromLeft (row.getWidth() / 2)); place (link, row);
    }
}

void FinishLimiterEditor::timerCallback()
{
    auto& m = proc.meters();
    auto fall = [] (float current, float v) { return v >= current ? v : jmax (v, current - 1.5f); };
    inPeak = fall (inPeak, m.inPeakDb.load());
    outPk = fall (outPk, m.outPeakDb.load());
    curve.push (m.grDb.load(), m.shortTermLufs.load());
    curve.repaint();
    repaint (sideArea);
}

void FinishLimiterEditor::paint (Graphics& g)
{
    using namespace xazaui;
    g.fillAll (background);
    g.addTransform (content.getTransform());
    g.setColour (text); g.setFont (FontOptions (19.0f, Font::bold));
    g.drawText ("XAZA FINISH LIMITER", 16, 8, 340, 24, Justification::centredLeft);
    g.setColour (green); g.setFont (FontOptions (10.0f));
    g.drawText ("XAZAINSPAIN AUDIO TECHNOLOGIES", 16, 30, 300, 14, Justification::centredLeft);
    g.setColour (panelEdge); g.drawHorizontalLine (56, 0.0f, (float) designW);
    const std::pair<Rectangle<int>, const char*> groups[] = { { harmArea, "LIMITER" }, { shapeArea, "OUTPUT FORMAT / MONITOR" }, { sideArea, "OUTPUT" } };
    const Colour gc[] = { harmEven, harmOdd, panelEdge };
    int i = 0;
    for (const auto& [a, name] : groups)
    {
        g.setColour (panel); g.fillRoundedRectangle (a.toFloat(), 4.0f);
        g.setColour (gc[i].withAlpha (0.6f)); g.drawRoundedRectangle (a.toFloat(), 4.0f, 1.0f);
        g.setColour (i < 2 ? gc[i] : dim); g.setFont (FontOptions (11.0f, Font::bold));
        g.drawText (name, a.reduced (10, 6).removeFromTop (14), Justification::centredLeft);
        ++i;
    }
    auto s = sideArea.reduced (10, 8);
    s.setY (link.slider.getBottom() + 12);
    auto line = [&] (const String& name, float value)
    {
        auto r = s.removeFromTop (32);
        g.setColour (dim); g.setFont (FontOptions (10.0f, Font::bold)); g.drawText (name, r.removeFromTop (13), Justification::centredLeft);
        g.setColour (value > -0.1f ? red : text); g.setFont (FontOptions (14.0f, Font::bold));
        g.drawText (value <= -119.0f ? String ("-inf") : String (value, 1) + " dBFS", r, Justification::centredLeft);
    };
    line ("IN PEAK", inPeak);
    line ("OUT PEAK", outPk);
    auto lufs = [&] (const String& name, float value)
    {
        auto r = s.removeFromTop (32);
        g.setColour (dim); g.setFont (FontOptions (10.0f, Font::bold)); g.drawText (name, r.removeFromTop (13), Justification::centredLeft);
        g.setColour (text); g.setFont (FontOptions (14.0f, Font::bold));
        g.drawText (value <= -119.0f ? String ("-inf") : String (value, 1) + " LUFS", r, Justification::centredLeft);
    };
    lufs ("SHORT-TERM", proc.meters().shortTermLufs.load());
    lufs ("INTEGRATED", proc.meters().integratedLufs.load());
    
    g.setColour (dim); g.setFont (FontOptions (10.0f, Font::bold));
    g.drawText ("LATENCY  " + String (proc.latencySamples()) + " smp", s.removeFromTop (16), Justification::centredLeft);
}
