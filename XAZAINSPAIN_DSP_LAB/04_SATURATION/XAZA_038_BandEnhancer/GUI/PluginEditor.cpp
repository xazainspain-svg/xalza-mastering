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
using namespace xaza::bde;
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

    // mode curve (drive applied), input / output +-1.5
    g.setColour (dim); g.setFont (FontOptions (11.0f, Font::bold));
    g.drawText ("MODE CURVE (drive applied)", left.removeFromTop (16).toNearestInt(), Justification::centredLeft);
    auto sq = left.reduced (4.0f);
    const float side = std::min (sq.getWidth(), sq.getHeight());
    sq = sq.withSizeKeepingCentre (side, side);
    g.setColour (background); g.fillRect (sq);
    g.setColour (panelEdge); g.drawRect (sq); g.drawLine (sq.getCentreX(), sq.getY(), sq.getCentreX(), sq.getBottom()); g.drawLine (sq.getX(), sq.getCentreY(), sq.getRight(), sq.getCentreY());
    auto map = [&] (double x, double y) { return Point<float> (sq.getCentreX() + (float) (x / 1.5) * side * 0.5f, sq.getCentreY() - (float) (jlimit (-1.5, 1.5, y) / 1.5) * side * 0.5f); };
    g.setColour (dim.withAlpha (0.5f)); g.drawLine (Line<float> (map (-1.5, -1.5), map (1.5, 1.5)), 1.0f);
    Path pa;
    for (int i = 0; i <= 240; ++i)
    {
        const double x = -1.5 + 3.0 * i / 240.0, y = transfer (p, x);
        if (i == 0) pa.startNewSubPath (map (x, y)); else pa.lineTo (map (x, y));
    }
    g.setColour (green); g.strokePath (pa, PathStrokeType (2.0f));

    // small-signal response (exact formula of the engine) with the band centres
    g.setColour (dim); g.setFont (FontOptions (11.0f, Font::bold));
    g.drawText ("SMALL-SIGNAL RESPONSE (dB, mix 100 %) + BAND CENTRES", area.removeFromTop (16).toNearestInt(), Justification::centredLeft);
    auto plot = area.reduced (34.0f, 4.0f).withTrimmedBottom (14.0f);
    g.setColour (background); g.fillRect (plot);
    const double fsv = proc.getSampleRate() > 0 ? proc.getSampleRate() : 48000.0;
    auto fx = [&] (double f) { return plot.getX() + plot.getWidth() * (float) (std::log (f / 20.0) / std::log (1000.0)); };
    auto dy = [&] (double db) { return jmap ((float) jlimit (-9.0, 15.0, db), -9.0f, 15.0f, plot.getBottom(), plot.getY()); };
    g.setFont (FontOptions (10.0f));
    for (double db : { -6.0, 0.0, 6.0, 12.0 })
    {
        g.setColour (exactlyEqual (db, 0.0) ? dim.withAlpha (0.6f) : panelEdge); g.drawHorizontalLine ((int) dy (db), plot.getX(), plot.getRight());
        g.setColour (dim.withAlpha (0.7f)); g.drawText (String ((int) db), (int) plot.getX() - 32, (int) dy (db) - 6, 28, 12, Justification::centredRight);
    }
    for (double f : { 100.0, 1000.0, 10000.0 })
    {
        g.setColour (panelEdge); g.drawVerticalLine ((int) fx (f), plot.getY(), plot.getBottom());
        g.setColour (dim); g.drawText (f >= 1000.0 ? String ((int) (f / 1000.0)) + "k" : String ((int) f), (int) fx (f) - 20, (int) plot.getBottom() + 2, 40, 12, Justification::centred);
    }
    Path resp;
    for (int i = 0; i <= 300; ++i)
    {
        const double f = 20.0 * std::pow (1000.0, i / 300.0);
        const auto pt = Point<float> (fx (f), dy (f < 0.5 * fsv ? smallSignalDb (p, fsv, f) : 0.0));
        if (i == 0) resp.startNewSubPath (pt); else resp.lineTo (pt);
    }
    g.setColour (green); g.strokePath (resp, PathStrokeType (2.0f));
    for (int k = 0; k < numBands; ++k)
    {
        const float x = fx (p.freqHz[(size_t) k]), y = dy (p.gainDb[(size_t) k]);
        g.setColour (harmEven); g.fillEllipse (x - 5.0f, y - 5.0f, 10.0f, 10.0f);
        g.setColour (background); g.setFont (FontOptions (9.0f, Font::bold)); g.drawText (String (k + 1), (int) x - 5, (int) y - 5, 10, 10, Justification::centred);
    }
}

BandEnhancerEditor::BandEnhancerEditor (BandEnhancerProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);
    content.addAndMakeVisible (curve);
    for (int k = 0; k < numBands; ++k)
    {
        const String n (k + 1);
        setupKnob (freq[(size_t) k], ("FREQ " + n).toRawUTF8(), "Centre of the band whose content is saturated and added back.", "f" + n, xazaui::dim);
        setupKnob (amount[(size_t) k], ("AMT " + n).toRawUTF8(), "Gain of the saturated band added to the signal (0 dB = band off; negative values pull the band down).", "g" + n, harmEven);
    }
    setupKnob (width, "WIDTH", "Q of every band (band-pass, 12 dB/oct skirts).", "width", xazaui::dim);
    setupKnob (drive, "DRIVE", "Drive into the band saturators (0-24 dB). The small-signal level does not change.", "drive", harmEven);
    setupKnob (mix, "MIX", "Amount of the enhanced signal against the untouched (latency-aligned) input.", "mix", harmOdd);
    setupKnob (output, "OUTPUT", "Output gain.", "output", xazaui::green);
    mode.addItemList ({ "Clean", "Soft", "Warm", "Rectify" }, 1);
    mode.setTooltip ("Clean: linear (parallel EQ). Soft: odd harmonics. Warm: asymmetric (even + odd). Rectify: strong even harmonics.");
    modeAtt = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (proc.state, "mode", mode);
    content.addAndMakeVisible (mode);
    int id = 1;
    for (const auto& fp : BandEnhancerProcessor::factoryPresets()) presets.addItem (fp.name, id++);
    presets.setTextWhenNothingSelected ("Factory presets");
    presets.onChange = [this] { proc.applyFactoryPreset (presets.getSelectedId() - 1); };
    content.addAndMakeVisible (presets);
    setResizable (true, true);
    setResizeLimits (designW * 6 / 10, designH * 6 / 10, designW * 2, designH * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) designW / designH);
    setSize (designW, designH);
    startTimerHz (30);
}

BandEnhancerEditor::~BandEnhancerEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void BandEnhancerEditor::setupKnob (Knob& k, const char* name, const char* tip, const String& paramId, Colour c)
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

void BandEnhancerEditor::resized()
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
        const int w = a.getWidth() / numBands;
        for (int k = 0; k < numBands; ++k)
        {
            auto col = a.removeFromLeft (w);
            place (freq[(size_t) k], col.removeFromLeft (col.getWidth() / 2)); place (amount[(size_t) k], col);
        }
        auto b = shapeArea.reduced (6, 6); b.removeFromTop (18);
        const int v = b.getWidth() / 4;
        place (width, b.removeFromLeft (v)); place (drive, b.removeFromLeft (v));
        mode.setBounds (b.removeFromLeft (v).reduced (4, 0).withSizeKeepingCentre (v - 8, 26));
        place (mix, b);
    }
    auto s = sideArea.reduced (10, 8);
    s.removeFromTop (18);
    place (output, s.removeFromTop (100).reduced (16, 0));
}

void BandEnhancerEditor::timerCallback()
{
    auto& m = proc.meters();
    auto fall = [] (float current, float v) { return v >= current ? v : jmax (v, current - 1.5f); };
    inPeak = fall (inPeak, m.inPeakDb.load());
    outPk = fall (outPk, m.outPeakDb.load());
    colPk = fall (colPk, m.colourDb.load());
    curve.repaint();
    repaint (sideArea);
}

void BandEnhancerEditor::paint (Graphics& g)
{
    using namespace xazaui;
    g.fillAll (background);
    g.addTransform (content.getTransform());
    g.setColour (text); g.setFont (FontOptions (19.0f, Font::bold));
    g.drawText ("XAZA BAND ENHANCER", 16, 8, 340, 24, Justification::centredLeft);
    g.setColour (green); g.setFont (FontOptions (10.0f));
    g.drawText ("XAZAINSPAIN AUDIO TECHNOLOGIES", 16, 30, 300, 14, Justification::centredLeft);
    g.setColour (panelEdge); g.drawHorizontalLine (56, 0.0f, (float) designW);
    const std::pair<Rectangle<int>, const char*> groups[] = { { harmArea, "BANDS (FREQ / AMOUNT)" }, { shapeArea, "CHARACTER" }, { sideArea, "OUTPUT" } };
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
    s.setY (output.slider.getBottom() + 14);
    auto line = [&] (const String& name, float value)
    {
        auto r = s.removeFromTop (32);
        g.setColour (dim); g.setFont (FontOptions (10.0f, Font::bold)); g.drawText (name, r.removeFromTop (13), Justification::centredLeft);
        g.setColour (value > -0.1f ? red : text); g.setFont (FontOptions (14.0f, Font::bold));
        g.drawText (value <= -119.0f ? String ("-inf") : String (value, 1) + " dBFS", r, Justification::centredLeft);
    };
    line ("IN PEAK", inPeak);
    line ("OUT PEAK", outPk);
    line ("ENHANCE PEAK", colPk);
    g.setColour (dim); g.setFont (FontOptions (10.0f, Font::bold));
    g.drawText ("LATENCY  " + String (proc.latencySamples()) + " smp", s.removeFromTop (16), Justification::centredLeft);
}
