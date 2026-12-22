#include "PluginEditor.h"

using namespace juce;


namespace
{
using namespace xaza::pgm;
const juce::Colour lowColour (xazaui::serA), boostColour (xazaui::serB), attenColour (xazaui::serC);
}

using namespace juce;

float CurveView::freqToX (double f) const { const auto r = plot(); return r.getX() + r.getWidth() * (float) (std::log (f / fLo) / std::log (fHi / fLo)); }
float CurveView::dbToY (double db) const { const auto r = plot(); return jmap ((float) jlimit (-dbRange, dbRange, db), (float) -dbRange, (float) dbRange, r.getBottom(), r.getY()); }

void CurveView::paint (Graphics& g)
{
    using namespace xazaui;
    XAZA_SCREEN;
    const auto r = plot();
    screenBox (g, getLocalBounds().toFloat());
    g.setFont (xazaui::uiFont (10.0f));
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
    xazaui::strokeTrace (g, pathFor (-1), green, 2.4f);
    g.setColour (dim); g.setFont (xazaui::uiFont (10.0f));
    g.drawText ("thin lines: each section alone", r.reduced (6, 4).toNearestInt(), Justification::topRight);
}

ProgramEqEditor::ProgramEqEditor (ProgramEqProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);
    content.addAndMakeVisible (visual);
    content.addAndMakeVisible (assist);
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
    content.sendLookAndFeelChange();   // value boxes are created before the skin is known
    setResizable (true, true);
    setResizeLimits (fullW * 6 / 10, fullH * 6 / 10, fullW * 2, fullH * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) fullW / fullH);
    setSize (fullW, fullH);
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
    k.label.setFont (xazaui::uiFont (11.0f, Font::bold));
    k.attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.state, paramId, k.slider);
    content.addAndMakeVisible (k.slider);
    content.addAndMakeVisible (k.label);
}

void ProgramEqEditor::resized()
{
    content.setBounds (0, 0, fullW, fullH);
    assist.setBounds ({});   // not part of the arrangement
    content.setTransform (AffineTransform::scale ((float) getWidth() / fullW, (float) getHeight() / fullH));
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
    visual.place (content, Rectangle<int> (0, 56, designW, designH - 56).reduced (16, 10), { &lowArea, &boostArea, &attenArea, &sideArea });
    assist.place (16, fullH - assist.height, fullW - 32);
}

void ProgramEqEditor::timerCallback()
{
    auto& m = proc.meters();
    auto fall = [] (float current, float v) { return v >= current ? v : jmax (v, current - 1.5f); };
    inPeak = fall (inPeak, m.inPeakDb.load());
    outPk = fall (outPk, m.outPeakDb.load());
    curve.repaint();
    repaint (sideArea.transformedBy (content.getTransform()));
}

void ProgramEqEditor::paint (Graphics& g)
{
    using namespace xazaui;
    g.addTransform (content.getTransform());
    lnf.paintFace (g, content, fullW, fullH);
    const std::pair<Rectangle<int>, const char*> groups[] = { { lowArea, "LOW" }, { boostArea, "HIGH BOOST" }, { attenArea, "HIGH ATTEN" }, { sideArea, "OUTPUT" } };
    int i = 0;
    for (const auto& [a, name] : groups)
    {
        panelBox (g, a, name, i);
        ++i;
    }
    auto s = sideArea.reduced (10, 8);
    s.setY (output.slider.getBottom() + 10);
    auto line = [&] (const String& name, float value)
    {
        auto r = s.removeFromTop (32);
        g.setColour (dim); g.setFont (xazaui::uiFont (10.0f, Font::bold)); g.drawText (name, r.removeFromTop (13), Justification::centredLeft);
        g.setColour (value > -0.1f ? red : text); g.setFont (xazaui::uiFont (14.0f, Font::bold));
        g.drawText (value <= -119.0f ? String ("-inf") : String (value, 1) + " dBFS", r, Justification::centredLeft);
    };
    line ("IN PEAK", inPeak);
    line ("OUT PEAK", outPk);
    g.setColour (dim); g.setFont (xazaui::uiFont (10.0f, Font::bold));
    g.drawText ("LATENCY  0 smp", s.removeFromTop (16), Justification::centredLeft);
}
