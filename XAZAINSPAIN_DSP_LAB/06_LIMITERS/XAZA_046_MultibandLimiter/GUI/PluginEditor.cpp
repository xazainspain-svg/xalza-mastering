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
using namespace xaza::mbl;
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

    // live gain reduction per band and of the final stage
    const Colour bandCol[] = { harmEven, green, harmOdd, Colour (0xffc77dff) };
    auto& m = proc.meters();
    g.setColour (dim); g.setFont (FontOptions (11.0f, Font::bold));
    g.drawText ("GAIN REDUCTION (dB)", left.removeFromTop (16).toNearestInt(), Justification::centredLeft);
    auto meter = left.reduced (4.0f).withTrimmedBottom (16.0f).withTrimmedLeft (24.0f);
    g.setColour (background); g.fillRect (meter);
    auto gy = [&] (double db) { return jmap ((float) jlimit (0.0, 24.0, -db), 0.0f, 24.0f, meter.getY(), meter.getBottom()); };
    g.setFont (FontOptions (10.0f));
    for (double db : { 0.0, -6.0, -12.0, -18.0, -24.0 })
    {
        g.setColour (panelEdge); g.drawHorizontalLine ((int) gy (db), meter.getX(), meter.getRight());
        g.setColour (dim.withAlpha (0.7f)); g.drawText (String ((int) db), (int) meter.getX() - 26, (int) gy (db) - 6, 22, 12, Justification::centredRight);
    }
    const char* names[] = { "LOW", "LO-MID", "HI-MID", "HIGH", "FINAL" };
    const float slot = meter.getWidth() / 5.0f;
    for (int k = 0; k < 5; ++k)
    {
        const double gr = k < numBands ? (double) m.bandGrDb[(size_t) k].load() : (double) m.finalGrDb.load();
        auto r = Rectangle<float> (meter.getX() + slot * k + slot * 0.2f, meter.getY(), slot * 0.6f, gy (gr) - meter.getY());
        g.setColour ((k < numBands ? bandCol[k] : text).withAlpha (0.85f)); g.fillRect (r);
        g.setColour (dim); g.drawText (names[k], (int) (meter.getX() + slot * k), (int) meter.getBottom() + 2, (int) slot, 12, Justification::centred);
    }

    // crossover split (LR4 magnitudes; their sum is an allpass)
    g.setColour (dim); g.setFont (FontOptions (11.0f, Font::bold));
    g.drawText ("BAND SPLIT (LR4, sum = flat)", area.removeFromTop (16).toNearestInt(), Justification::centredLeft);
    auto plot = area.reduced (34.0f, 4.0f).withTrimmedBottom (14.0f);
    g.setColour (background); g.fillRect (plot);
    const double fsv = 48000.0;
    auto fx = [&] (double f) { return plot.getX() + plot.getWidth() * (float) (std::log (f / 20.0) / std::log (1000.0)); };
    auto dy = [&] (double db) { return jmap ((float) jlimit (-48.0, 6.0, db), -48.0f, 6.0f, plot.getBottom(), plot.getY()); };
    g.setFont (FontOptions (10.0f));
    for (double db : { -36.0, -24.0, -12.0, 0.0 })
    {
        g.setColour (panelEdge); g.drawHorizontalLine ((int) dy (db), plot.getX(), plot.getRight());
        g.setColour (dim.withAlpha (0.7f)); g.drawText (String ((int) db), (int) plot.getX() - 32, (int) dy (db) - 6, 28, 12, Justification::centredRight);
    }
    for (double f : { 100.0, 1000.0, 10000.0 })
    {
        g.setColour (panelEdge); g.drawVerticalLine ((int) fx (f), plot.getY(), plot.getBottom());
        g.setColour (dim); g.drawText (f >= 1000.0 ? String ((int) (f / 1000.0)) + "k" : String ((int) f), (int) fx (f) - 20, (int) plot.getBottom() + 2, 40, 12, Justification::centred);
    }
    std::array<BiquadCoeffs, 3> lp, hp;
    for (int j = 0; j < 3; ++j)
    {
        const double hz = std::min (p.xoHz[(size_t) j], 0.45 * fsv);
        lp[(size_t) j] = designBiquad (FilterType::LowPass, fsv, hz, 0.7071067811865476);
        hp[(size_t) j] = designBiquad (FilterType::HighPass, fsv, hz, 0.7071067811865476);
    }
    for (int k = 0; k < numBands; ++k)
    {
        Path pa;
        for (int i = 0; i <= 300; ++i)
        {
            const double f = 20.0 * std::pow (1000.0, i / 300.0);
            double db = 0.0;
            for (int j = 0; j < k; ++j) db += 2.0 * hp[(size_t) j].magnitudeDb (f, fsv);
            if (k < numBands - 1) db += 2.0 * lp[(size_t) k].magnitudeDb (f, fsv);
            const auto pt = Point<float> (fx (f), dy (db));
            if (i == 0) pa.startNewSubPath (pt); else pa.lineTo (pt);
        }
        g.setColour (bandCol[k]); g.strokePath (pa, PathStrokeType (2.0f));
    }
}

MultibandLimiterEditor::MultibandLimiterEditor (MultibandLimiterProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);
    content.addAndMakeVisible (curve);
    const char* bn[] = { "LOW", "LO-MID", "HI-MID", "HIGH" };
    const Colour bc[] = { harmEven, xazaui::green, harmOdd, Colour (0xffc77dff) };
    for (int k = 0; k < numBands; ++k)
    {
        const String n (k + 1);
        setupKnob (bandThr[(size_t) k], (String (bn[k]) + " THR").toRawUTF8(), "Peak threshold of this band: its samples are held at or below this level (2 ms lookahead).", "t" + n, bc[k]);
        setupKnob (bandRel[(size_t) k], (String (bn[k]) + " REL").toRawUTF8(), "Release of this band's limiter. Longer = less distortion on low notes, more pumping.", "r" + n, bc[k]);
    }
    setupKnob (input, "INPUT", "Gain before the band split (0-24 dB).", "input", xazaui::dim);
    const char* xn[] = { "XO 1", "XO 2", "XO 3" };
    for (int j = 0; j < 3; ++j) setupKnob (xo[(size_t) j], xn[j], "Crossover between neighbouring bands (LR4; the bands sum back to an allpass).", "x" + String (j + 1), xazaui::dim);
    setupKnob (ceiling, "CEILING", "Output ceiling of the final full-band limiter (sample peak; every sample stays at or below it).", "ceiling", xazaui::green);
    setupKnob (finalRel, "FINAL REL", "Release of the final limiter.", "frel", xazaui::green);
    setupKnob (link, "LINK", "Stereo link of every limiter: 100 % = same gain on both channels.", "link", xazaui::green);
    int id = 1;
    for (const auto& fp : MultibandLimiterProcessor::factoryPresets()) presets.addItem (fp.name, id++);
    presets.setTextWhenNothingSelected ("Factory presets");
    presets.onChange = [this] { proc.applyFactoryPreset (presets.getSelectedId() - 1); };
    content.addAndMakeVisible (presets);
    setResizable (true, true);
    setResizeLimits (designW * 6 / 10, designH * 6 / 10, designW * 2, designH * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) designW / designH);
    setSize (designW, designH);
    startTimerHz (30);
}

MultibandLimiterEditor::~MultibandLimiterEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void MultibandLimiterEditor::setupKnob (Knob& k, const char* name, const char* tip, const String& paramId, Colour c)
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

void MultibandLimiterEditor::resized()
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
    harmArea = strip.removeFromLeft ((strip.getWidth() - 10) * 64 / 100); strip.removeFromLeft (10);
    shapeArea = strip;
    auto place = [] (Knob& k, Rectangle<int> r) { r = r.reduced (3, 0); k.label.setBounds (r.removeFromTop (14)); k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, juce::jmin (74, r.getWidth()), 18); k.slider.setBounds (r); };
    {
        auto a = harmArea.reduced (6, 6); a.removeFromTop (18);
        const int w = a.getWidth() / 8;
        for (int k = 0; k < numBands; ++k) { place (bandThr[(size_t) k], a.removeFromLeft (w)); place (bandRel[(size_t) k], a.removeFromLeft (w)); }
        auto b = shapeArea.reduced (6, 6); b.removeFromTop (18);
        const int v = b.getWidth() / 4;
        place (input, b.removeFromLeft (v));
        for (int j = 0; j < 2; ++j) place (xo[(size_t) j], b.removeFromLeft (v));
        place (xo[2], b);
    }
    auto s = sideArea.reduced (10, 8);
    s.removeFromTop (18);
    {
        auto row = s.removeFromTop (96);
        place (ceiling, row.removeFromLeft (row.getWidth() / 2)); place (finalRel, row);
        s.removeFromTop (6);
        place (link, s.removeFromTop (96).reduced (30, 0));
    }
}

void MultibandLimiterEditor::timerCallback()
{
    auto& m = proc.meters();
    auto fall = [] (float current, float v) { return v >= current ? v : jmax (v, current - 1.5f); };
    inPeak = fall (inPeak, m.inPeakDb.load());
    outPk = fall (outPk, m.outPeakDb.load());
    curve.repaint();
    repaint (sideArea);
}

void MultibandLimiterEditor::paint (Graphics& g)
{
    using namespace xazaui;
    g.fillAll (background);
    g.addTransform (content.getTransform());
    g.setColour (text); g.setFont (FontOptions (19.0f, Font::bold));
    g.drawText ("XAZA MULTIBAND LIMITER", 16, 8, 340, 24, Justification::centredLeft);
    g.setColour (green); g.setFont (FontOptions (10.0f));
    g.drawText ("XAZAINSPAIN AUDIO TECHNOLOGIES", 16, 30, 300, 14, Justification::centredLeft);
    g.setColour (panelEdge); g.drawHorizontalLine (56, 0.0f, (float) designW);
    const std::pair<Rectangle<int>, const char*> groups[] = { { harmArea, "BANDS (THRESHOLD / RELEASE)" }, { shapeArea, "INPUT / CROSSOVERS" }, { sideArea, "FINAL LIMITER" } };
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
    
    g.setColour (dim); g.setFont (FontOptions (10.0f, Font::bold));
    g.drawText ("LATENCY  " + String (proc.latencySamples()) + " smp", s.removeFromTop (16), Justification::centredLeft);
}
