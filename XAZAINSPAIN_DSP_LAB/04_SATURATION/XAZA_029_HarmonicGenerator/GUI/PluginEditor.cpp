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
using namespace xaza::hgn;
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
    auto bars = area.removeFromLeft (area.getWidth() * 0.58f);
    area.removeFromLeft (16.0f);

    // harmonic bars: exact levels for a sine at the reference (drive), with mix
    g.setColour (dim); g.setFont (FontOptions (11.0f, Font::bold));
    g.drawText ("HARMONICS AT REFERENCE " + String (-p.driveDb, 1) + " dBFS (dBc)", bars.removeFromTop (16).toNearestInt(), Justification::centredLeft);
    auto plot = bars.reduced (34.0f, 4.0f).withTrimmedBottom (14.0f);
    auto dbToY = [&] (double db) { return jmap ((float) jlimit (-96.0, 0.0, db), -96.0f, 0.0f, plot.getBottom(), plot.getY()); };
    g.setFont (FontOptions (10.0f));
    for (double db = 0.0; db >= -96.0; db -= 12.0)
    {
        const float y = dbToY (db);
        g.setColour (panelEdge); g.drawHorizontalLine ((int) y, plot.getX(), plot.getRight());
        g.setColour (dim.withAlpha (0.7f)); g.drawText (String ((int) db), (int) plot.getX() - 32, (int) y - 6, 28, 12, Justification::centredRight);
    }
    const auto pred = predictHarmonicsDb (p.levelDb);
    const double mixDb = gainToDb (std::max (p.mix, 1.0e-6));
    const float slot = plot.getWidth() / numHarmonics;
    for (int h = 0; h < numHarmonics; ++h)
    {
        const double v = pred[(size_t) h] + mixDb;
        const auto col = (h % 2 == 0) ? harmEven : harmOdd;
        auto r = Rectangle<float> (plot.getX() + slot * (float) h + slot * 0.22f, dbToY (v), slot * 0.56f, plot.getBottom() - dbToY (v));
        g.setColour (col.withAlpha (0.85f)); g.fillRect (r);
        g.setColour (text); g.drawText (v < -95.0 ? String ("off") : String (v, 1), (int) r.getX() - 10, (int) r.getY() - 15, (int) r.getWidth() + 20, 13, Justification::centred);
        g.setColour (dim); g.drawText ("H" + String (h + 2), (int) (plot.getX() + slot * (float) h), (int) plot.getBottom() + 2, (int) slot, 12, Justification::centred);
    }

    // transfer: output vs input over +-1.25 x reference (dry + generator, mix applied)
    g.setColour (dim); g.setFont (FontOptions (11.0f, Font::bold));
    g.drawText ("TRANSFER (x reference)", area.removeFromTop (16).toNearestInt(), Justification::centredLeft);
    auto sq = area.reduced (6.0f);
    const float side = std::min (sq.getWidth(), sq.getHeight());
    sq = sq.withSizeKeepingCentre (side, side);
    g.setColour (background); g.fillRect (sq);
    g.setColour (panelEdge); g.drawRect (sq); g.drawLine (sq.getCentreX(), sq.getY(), sq.getCentreX(), sq.getBottom()); g.drawLine (sq.getX(), sq.getCentreY(), sq.getRight(), sq.getCentreY());
    const Poly poly = solvePoly (p.levelDb);
    auto map = [&] (double x, double y) { return Point<float> (sq.getCentreX() + (float) (x / 1.25) * side * 0.5f, sq.getCentreY() - (float) (y / 1.25) * side * 0.5f); };
    g.setColour (dim.withAlpha (0.5f)); g.drawLine (Line<float> (map (-1.25, -1.25), map (1.25, 1.25)), 1.0f);
    Path pa;
    for (int i = 0; i <= 200; ++i)
    {
        const double x = -1.25 + 2.5 * i / 200.0, y = x + p.mix * evalPoly (poly, std::clamp (x, -1.0, 1.0));
        if (i == 0) pa.startNewSubPath (map (x, y)); else pa.lineTo (map (x, y));
    }
    g.setColour (green); g.strokePath (pa, PathStrokeType (2.0f));
}

HarmonicGeneratorEditor::HarmonicGeneratorEditor (HarmonicGeneratorProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);
    content.addAndMakeVisible (curve);
    setupKnob (drive, "DRIVE", "Sets the reference: a sine at -drive dBFS gets exactly the harmonic levels shown. Louder input stops growing above it; quieter input gets less distortion.", "drive", xazaui::green);
    const char* hn[] = { "H2", "H3", "H4", "H5" };
    const char* ht[] = { "2nd harmonic level at the reference (dBc). Even: in phase.", "3rd harmonic level at the reference (dBc). Odd: compressive.",
                         "4th harmonic level at the reference (dBc). Also adds to the 2nd.", "5th harmonic level at the reference (dBc). Also adds to the 3rd." };
    for (int h = 0; h < numHarmonics; ++h) setupKnob (harm[(size_t) h], hn[h], ht[h], "h" + String (h + 2), h % 2 == 0 ? harmEven : harmOdd);
    setupKnob (focusLow, "FOCUS LOW", "High-pass on the generator input only: lower frequencies stay clean.", "focusLow", xazaui::dim);
    setupKnob (focusHigh, "FOCUS HIGH", "Low-pass on the generator input only.", "focusHigh", xazaui::dim);
    setupKnob (mix, "MIX", "Amount of the generated harmonics added to the dry signal.", "mix", xazaui::green);
    setupKnob (output, "OUTPUT", "Output gain.", "output", xazaui::green);
    route.addItemList ({ "Stereo", "Mid", "Side" }, 1);
    route.setTooltip ("Generate on both channels, on the Mid only or on the Side only.");
    routeAtt = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (proc.state, "route", route);
    content.addAndMakeVisible (route);
    int id = 1;
    for (const auto& fp : HarmonicGeneratorProcessor::factoryPresets()) presets.addItem (fp.name, id++);
    presets.setTextWhenNothingSelected ("Factory presets");
    presets.onChange = [this] { proc.applyFactoryPreset (presets.getSelectedId() - 1); };
    content.addAndMakeVisible (presets);
    setResizable (true, true);
    setResizeLimits (designW * 6 / 10, designH * 6 / 10, designW * 2, designH * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) designW / designH);
    setSize (designW, designH);
    startTimerHz (30);
}

HarmonicGeneratorEditor::~HarmonicGeneratorEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void HarmonicGeneratorEditor::setupKnob (Knob& k, const char* name, const char* tip, const String& paramId, Colour c)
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

void HarmonicGeneratorEditor::resized()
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
    const int unit = (strip.getWidth() - 10) / 9;
    harmArea = strip.removeFromLeft (unit * 5); strip.removeFromLeft (10);
    shapeArea = strip;
    auto place = [] (Knob& k, Rectangle<int> r) { r = r.reduced (4, 0); k.label.setBounds (r.removeFromTop (14)); k.slider.setBounds (r); };
    auto row = [&] (Rectangle<int> a, std::initializer_list<Knob*> ks)
    {
        a = a.reduced (6, 6); a.removeFromTop (18);
        const int w = a.getWidth() / (int) ks.size();
        for (auto* k : ks) place (*k, a.removeFromLeft (w));
    };
    row (harmArea, { &drive, &harm[0], &harm[1], &harm[2], &harm[3] });
    row (shapeArea, { &focusLow, &focusHigh, &mix });
    auto s = sideArea.reduced (10, 8);
    s.removeFromTop (18);
    place (output, s.removeFromTop (100).reduced (16, 0));
    s.removeFromTop (8);
    route.setBounds (s.removeFromTop (24).reduced (6, 0));
}

void HarmonicGeneratorEditor::timerCallback()
{
    auto& m = proc.meters();
    auto fall = [] (float current, float v) { return v >= current ? v : jmax (v, current - 1.5f); };
    inPeak = fall (inPeak, m.inPeakDb.load());
    outPk = fall (outPk, m.outPeakDb.load());
    genPk = fall (genPk, m.genPeakDb.load());
    curve.repaint();
    repaint (sideArea);
}

void HarmonicGeneratorEditor::paint (Graphics& g)
{
    using namespace xazaui;
    g.fillAll (background);
    g.addTransform (content.getTransform());
    g.setColour (text); g.setFont (FontOptions (19.0f, Font::bold));
    g.drawText ("XAZA HARMONIC GENERATOR", 16, 8, 340, 24, Justification::centredLeft);
    g.setColour (green); g.setFont (FontOptions (10.0f));
    g.drawText ("XAZAINSPAIN AUDIO TECHNOLOGIES", 16, 30, 300, 14, Justification::centredLeft);
    g.setColour (panelEdge); g.drawHorizontalLine (56, 0.0f, (float) designW);
    const std::pair<Rectangle<int>, const char*> groups[] = { { harmArea, "HARMONICS" }, { shapeArea, "FOCUS / MIX" }, { sideArea, "OUTPUT" } };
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
    s.setY (route.getBottom() + 10);
    auto line = [&] (const String& name, float value)
    {
        auto r = s.removeFromTop (32);
        g.setColour (dim); g.setFont (FontOptions (10.0f, Font::bold)); g.drawText (name, r.removeFromTop (13), Justification::centredLeft);
        g.setColour (value > -0.1f ? red : text); g.setFont (FontOptions (14.0f, Font::bold));
        g.drawText (value <= -119.0f ? String ("-inf") : String (value, 1) + " dBFS", r, Justification::centredLeft);
    };
    line ("IN PEAK", inPeak);
    line ("OUT PEAK", outPk);
    line ("HARMONICS PEAK", genPk);
    g.setColour (dim); g.setFont (FontOptions (10.0f, Font::bold));
    g.drawText ("LATENCY  " + String (proc.latencySamples()) + " smp", s.removeFromTop (16), Justification::centredLeft);
}
