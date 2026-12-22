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
using namespace xaza::pgm;
const juce::Colour lowColour (0xffe0b341), boostColour (0xff4fb3e8), attenColour (0xffc77de8);
}

using namespace juce;

float CurveView::freqToX (double f) const { const auto r = plot(); return r.getX() + r.getWidth() * (float) (std::log (f / fLo) / std::log (fHi / fLo)); }
float CurveView::dbToY (double db) const { const auto r = plot(); return jmap ((float) jlimit (-dbRange, dbRange, db), (float) -dbRange, (float) dbRange, r.getBottom(), r.getY()); }

void CurveView::paint (Graphics& g)
{
    using namespace xazaui;
    const auto r = plot();
    g.setColour (panel); g.fillRoundedRectangle (getLocalBounds().toFloat(), 4.0f);
    g.setColour (panelEdge); g.drawRoundedRectangle (getLocalBounds().toFloat(), 4.0f, 1.0f);
    g.setFont (FontOptions (10.0f));
    for (double f : { 20.0, 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0, 20000.0 })
    {
        const float x = freqToX (f);
        g.setColour (panelEdge); g.drawVerticalLine ((int) x, r.getY(), r.getBottom());
        g.setColour (dim.withAlpha (0.7f));
        g.drawText (f >= 1000.0 ? String ((int) (f / 1000.0)) + "k" : String ((int) f), (int) x - 15, (int) r.getBottom() + 2, 30, 12, Justification::centred);
    }
    for (double db = -18.0; db <= 18.0; db += 6.0)
    {
        const float y = dbToY (db);
        g.setColour (std::abs (db) < 0.1 ? dim.withAlpha (0.5f) : panelEdge); g.drawHorizontalLine ((int) y, r.getX(), r.getRight());
        g.setColour (dim.withAlpha (0.7f)); g.drawText (String ((int) db), (int) r.getX() - 28, (int) y - 6, 24, 12, Justification::centredRight);
    }
    const auto p = proc.readParams();
    const double fs = proc.sampleRateForUi(), top = std::min (fHi, 0.499 * fs);
    auto pathFor = [&] (int only)
    {
        Path pa; bool first = true;
        for (float x = r.getX(); x <= r.getRight(); x += 1.5f)
        {
            const double f = fLo * std::pow (fHi / fLo, (double) ((x - r.getX()) / r.getWidth()));
            if (f > top) break;
            const auto pt = Point<float> (x, dbToY (responseDb (p, fs, f, only)));
            if (first) { pa.startNewSubPath (pt); first = false; } else pa.lineTo (pt);
        }
        return pa;
    };
    const Colour cols[] = { lowColour, lowColour, boostColour, attenColour };
    const double amounts[] = { p.lowBoost, p.lowAtten, p.highBoost, p.highAtten };
    for (int k = 0; k < numSections; ++k)
        if (amounts[k] > 0.0) { g.setColour (cols[k].withAlpha (0.45f)); g.strokePath (pathFor (k), PathStrokeType (1.0f)); }
    g.setColour (green); g.strokePath (pathFor (-1), PathStrokeType (2.4f));
    g.setColour (dim); g.setFont (FontOptions (10.0f));
    g.drawText ("thin lines: each section alone", r.reduced (6, 4).toNearestInt(), Justification::topRight);
}

ProgramEqEditor::ProgramEqEditor (ProgramEqProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);
    content.addAndMakeVisible (curve);
    setupKnob (lowFreq, "FREQ", "Low section frequency: 20, 30, 60 or 100 Hz.", "lowFreq", lowColour);
    setupKnob (lowBoost, "BOOST", "Low shelf boost (0-10 = 0 to +13.5 dB).", "lowBoost", lowColour);
    setupKnob (lowAtten, "ATTEN", "Low shelf attenuation (0-10 = 0 to -17.5 dB). With boost: bump below the frequency, dip above it.", "lowAtten", lowColour);
    setupKnob (highFreq, "FREQ", "High boost frequency: 3, 4, 5, 8, 10, 12 or 16 kHz.", "highFreq", boostColour);
    setupKnob (bandwidth, "BANDWIDTH", "High boost width: 0 sharp (Q 2.5) to 10 broad (Q 0.4).", "bandwidth", boostColour);
    setupKnob (highBoost, "BOOST", "High boost (0-10 = 0 to +16 dB).", "highBoost", boostColour);
    setupKnob (attenFreq, "FREQ", "High attenuation shelf frequency: 5, 10 or 20 kHz.", "attenFreq", attenColour);
    setupKnob (highAtten, "ATTEN", "High shelf attenuation, 6 dB/oct (0-10 = 0 to -16 dB).", "highAtten", attenColour);
    setupKnob (output, "OUTPUT", "Output gain.", "output", xazaui::green);
    int id = 1;
    for (const auto& fp : ProgramEqProcessor::factoryPresets()) presets.addItem (fp.name, id++);
    presets.setTextWhenNothingSelected ("Factory presets");
    presets.onChange = [this] { proc.applyFactoryPreset (presets.getSelectedId() - 1); };
    content.addAndMakeVisible (presets);
    setResizable (true, true);
    setResizeLimits (designW * 6 / 10, designH * 6 / 10, designW * 2, designH * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) designW / designH);
    setSize (designW, designH);
    startTimerHz (30);
}

ProgramEqEditor::~ProgramEqEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void ProgramEqEditor::setupKnob (Knob& k, const char* name, const char* tip, const String& paramId, Colour c)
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

void ProgramEqEditor::resized()
{
    content.setBounds (0, 0, designW, designH);
    content.setTransform (AffineTransform::scale ((float) getWidth() / designW, (float) getHeight() / designH));
    auto header = Rectangle<int> (0, 0, designW, 56).reduced (16, 12);
    presets.setBounds (header.removeFromRight (220));
    auto body = Rectangle<int> (0, 56, designW, designH - 56).reduced (16, 10);
    sideArea = body.removeFromRight (150);
    body.removeFromRight (12);
    auto strip = body.removeFromBottom (150);
    body.removeFromBottom (8);
    curve.setBounds (body);
    const int unit = (strip.getWidth() - 2 * 10) / 8;
    lowArea = strip.removeFromLeft (unit * 3); strip.removeFromLeft (10);
    boostArea = strip.removeFromLeft (unit * 3); strip.removeFromLeft (10);
    attenArea = strip;
    auto place = [] (Knob& k, Rectangle<int> r) { r = r.reduced (4, 0); k.label.setBounds (r.removeFromTop (14)); k.slider.setBounds (r); };
    auto row = [&] (Rectangle<int> a, std::initializer_list<Knob*> ks)
    {
        a = a.reduced (6, 6); a.removeFromTop (18);
        const int w = a.getWidth() / (int) ks.size();
        for (auto* k : ks) place (*k, a.removeFromLeft (w));
    };
    row (lowArea, { &lowFreq, &lowBoost, &lowAtten });
    row (boostArea, { &highFreq, &bandwidth, &highBoost });
    row (attenArea, { &attenFreq, &highAtten });
    auto s = sideArea.reduced (10, 8);
    s.removeFromTop (18);
    place (output, s.removeFromTop (100).reduced (16, 0));
}

void ProgramEqEditor::timerCallback()
{
    auto& m = proc.meters();
    auto fall = [] (float current, float v) { return v >= current ? v : jmax (v, current - 1.5f); };
    inPeak = fall (inPeak, m.inPeakDb.load());
    outPk = fall (outPk, m.outPeakDb.load());
    curve.repaint();
    repaint (sideArea);
}

void ProgramEqEditor::paint (Graphics& g)
{
    using namespace xazaui;
    g.fillAll (background);
    g.addTransform (content.getTransform());
    g.setColour (text); g.setFont (FontOptions (19.0f, Font::bold));
    g.drawText ("XAZA PROGRAM EQ", 16, 8, 340, 24, Justification::centredLeft);
    g.setColour (green); g.setFont (FontOptions (10.0f));
    g.drawText ("XAZAINSPAIN AUDIO TECHNOLOGIES", 16, 30, 300, 14, Justification::centredLeft);
    g.setColour (panelEdge); g.drawHorizontalLine (56, 0.0f, (float) designW);
    const std::pair<Rectangle<int>, const char*> groups[] = { { lowArea, "LOW" }, { boostArea, "HIGH BOOST" }, { attenArea, "HIGH ATTEN" }, { sideArea, "OUTPUT" } };
    const Colour gc[] = { lowColour, boostColour, attenColour, panelEdge };
    int i = 0;
    for (const auto& [a, name] : groups)
    {
        g.setColour (panel); g.fillRoundedRectangle (a.toFloat(), 4.0f);
        g.setColour (gc[i].withAlpha (0.6f)); g.drawRoundedRectangle (a.toFloat(), 4.0f, 1.0f);
        g.setColour (i < 3 ? gc[i] : dim); g.setFont (FontOptions (11.0f, Font::bold));
        g.drawText (name, a.reduced (10, 6).removeFromTop (14), Justification::centredLeft);
        ++i;
    }
    auto s = sideArea.reduced (10, 8);
    s.setY (output.slider.getBottom() + 10);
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
    g.drawText ("LATENCY  0 smp", s.removeFromTop (16), Justification::centredLeft);
}
