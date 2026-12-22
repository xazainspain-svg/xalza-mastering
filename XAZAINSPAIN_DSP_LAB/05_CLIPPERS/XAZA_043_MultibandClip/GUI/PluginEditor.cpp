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
using namespace xaza::mbc;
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

    // clip curve of each band (input and band drive applied, gain-compensated), input / output +-1.5
    const Colour bandCol[] = { harmEven, green, harmOdd };
    g.setColour (dim); g.setFont (FontOptions (11.0f, Font::bold));
    g.drawText ("BAND CLIP CURVES (low / mid / high)", left.removeFromTop (16).toNearestInt(), Justification::centredLeft);
    auto sq = left.reduced (4.0f);
    const float side = std::min (sq.getWidth(), sq.getHeight());
    sq = sq.withSizeKeepingCentre (side, side);
    g.setColour (background); g.fillRect (sq);
    g.setColour (panelEdge); g.drawRect (sq); g.drawLine (sq.getCentreX(), sq.getY(), sq.getCentreX(), sq.getBottom()); g.drawLine (sq.getX(), sq.getCentreY(), sq.getRight(), sq.getCentreY());
    auto map = [&] (double x, double y) { return Point<float> (sq.getCentreX() + (float) (x / 1.5) * side * 0.5f, sq.getCentreY() - (float) (jlimit (-1.5, 1.5, y) / 1.5) * side * 0.5f); };
    g.setColour (dim.withAlpha (0.5f)); g.drawLine (Line<float> (map (-1.5, -1.5), map (1.5, 1.5)), 1.0f);
    for (int k = numBands - 1; k >= 0; --k)
    {
        Path pa;
        for (int i = 0; i <= 240; ++i)
        {
            const double x = -1.5 + 3.0 * i / 240.0, y = bandTransfer (p, k, x);
            if (i == 0) pa.startNewSubPath (map (x, y)); else pa.lineTo (map (x, y));
        }
        g.setColour (bandCol[k]); g.strokePath (pa, PathStrokeType (k == 1 ? 2.0f : 1.6f));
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
    const auto lp1 = designBiquad (FilterType::LowPass, fsv, p.xoLowHz, 0.7071067811865476), hp1 = designBiquad (FilterType::HighPass, fsv, p.xoLowHz, 0.7071067811865476);
    const auto lp2 = designBiquad (FilterType::LowPass, fsv, p.xoHighHz, 0.7071067811865476), hp2 = designBiquad (FilterType::HighPass, fsv, p.xoHighHz, 0.7071067811865476);
    for (int k = 0; k < numBands; ++k)
    {
        Path pa;
        for (int i = 0; i <= 300; ++i)
        {
            const double f = 20.0 * std::pow (1000.0, i / 300.0);
            const double db = k == 0 ? 2.0 * lp1.magnitudeDb (f, fsv)
                            : k == 1 ? 2.0 * (hp1.magnitudeDb (f, fsv) + lp2.magnitudeDb (f, fsv))
                                     : 2.0 * (hp1.magnitudeDb (f, fsv) + hp2.magnitudeDb (f, fsv));
            const auto pt = Point<float> (fx (f), dy (db));
            if (i == 0) pa.startNewSubPath (pt); else pa.lineTo (pt);
        }
        g.setColour (bandCol[k]); g.strokePath (pa, PathStrokeType (2.0f));
    }
}

MultibandClipEditor::MultibandClipEditor (MultibandClipProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);
    content.addAndMakeVisible (curve);
    const char* bn[] = { "LOW", "MID", "HIGH" };
    const Colour bc[] = { harmEven, xazaui::green, harmOdd };
    for (int k = 0; k < numBands; ++k)
    {
        const String n (k + 1);
        setupKnob (bandDrive[(size_t) k], (String (bn[k]) + " DRV").toRawUTF8(), "Drive into this band's clipper; the band is scaled back after it, so unclipped material keeps its level.", "d" + n, bc[k]);
        setupKnob (bandCeil[(size_t) k], (String (bn[k]) + " CEIL").toRawUTF8(), "Clip level of this band (relative to full scale).", "c" + n, bc[k]);
    }
    setupKnob (knee, "KNEE", "Shared knee: 0 % = hard clip, 100 % = the curve bends from half the ceiling.", "knee", xazaui::dim);
    setupKnob (input, "INPUT", "Gain before the band split (0-18 dB).", "input", xazaui::dim);
    setupKnob (xoLow, "XO LOW", "Low / mid crossover (LR4).", "xoLow", xazaui::dim);
    setupKnob (xoHigh, "XO HIGH", "Mid / high crossover (LR4).", "xoHigh", xazaui::dim);
    setupKnob (output, "OUTPUT", "Output gain.", "output", xazaui::green);
    setupKnob (finalCeiling, "FINAL CEIL", "Ceiling of the final full-band clipper after the bands are summed.", "finalCeiling", xazaui::green);
    finalClip.addItemList ({ "Final Off", "Final On" }, 1);
    finalClip.setTooltip ("Full-band knee clip after the band sum. It catches peaks the bands build up together, at the cost of more aliasing on loud highs.");
    finalAtt = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (proc.state, "final", finalClip);
    content.addAndMakeVisible (finalClip);
    int id = 1;
    for (const auto& fp : MultibandClipProcessor::factoryPresets()) presets.addItem (fp.name, id++);
    presets.setTextWhenNothingSelected ("Factory presets");
    presets.onChange = [this] { proc.applyFactoryPreset (presets.getSelectedId() - 1); };
    content.addAndMakeVisible (presets);
    setResizable (true, true);
    setResizeLimits (designW * 6 / 10, designH * 6 / 10, designW * 2, designH * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) designW / designH);
    setSize (designW, designH);
    startTimerHz (30);
}

MultibandClipEditor::~MultibandClipEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void MultibandClipEditor::setupKnob (Knob& k, const char* name, const char* tip, const String& paramId, Colour c)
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

void MultibandClipEditor::resized()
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
    harmArea = strip.removeFromLeft ((strip.getWidth() - 10) * 60 / 100); strip.removeFromLeft (10);
    shapeArea = strip;
    auto place = [] (Knob& k, Rectangle<int> r) { r = r.reduced (3, 0); k.label.setBounds (r.removeFromTop (14)); k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, juce::jmin (74, r.getWidth()), 18); k.slider.setBounds (r); };
    {
        auto a = harmArea.reduced (6, 6); a.removeFromTop (18);
        const int w = a.getWidth() / 7;
        for (int k = 0; k < numBands; ++k) { place (bandDrive[(size_t) k], a.removeFromLeft (w)); place (bandCeil[(size_t) k], a.removeFromLeft (w)); }
        place (knee, a);
        auto b = shapeArea.reduced (6, 6); b.removeFromTop (18);
        const int v = b.getWidth() / 4;
        place (input, b.removeFromLeft (v)); place (xoLow, b.removeFromLeft (v)); place (xoHigh, b.removeFromLeft (v)); place (output, b);
    }
    auto s = sideArea.reduced (10, 8);
    s.removeFromTop (18);
    finalClip.setBounds (s.removeFromTop (26)); s.removeFromTop (6);
    place (finalCeiling, s.removeFromTop (100).reduced (16, 0));
}

void MultibandClipEditor::timerCallback()
{
    auto& m = proc.meters();
    auto fall = [] (float current, float v) { return v >= current ? v : jmax (v, current - 1.5f); };
    inPeak = fall (inPeak, m.inPeakDb.load());
    outPk = fall (outPk, m.outPeakDb.load());
    colPk = fall (colPk, m.colourDb.load());
    curve.repaint();
    repaint (sideArea);
}

void MultibandClipEditor::paint (Graphics& g)
{
    using namespace xazaui;
    g.fillAll (background);
    g.addTransform (content.getTransform());
    g.setColour (text); g.setFont (FontOptions (19.0f, Font::bold));
    g.drawText ("XAZA MULTIBAND CLIP", 16, 8, 340, 24, Justification::centredLeft);
    g.setColour (green); g.setFont (FontOptions (10.0f));
    g.drawText ("XAZAINSPAIN AUDIO TECHNOLOGIES", 16, 30, 300, 14, Justification::centredLeft);
    g.setColour (panelEdge); g.drawHorizontalLine (56, 0.0f, (float) designW);
    const std::pair<Rectangle<int>, const char*> groups[] = { { harmArea, "BANDS (DRIVE / CEILING)" }, { shapeArea, "INPUT / CROSSOVERS / OUTPUT" }, { sideArea, "FINAL CLIP" } };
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
    s.setY (finalCeiling.slider.getBottom() + 14);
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
