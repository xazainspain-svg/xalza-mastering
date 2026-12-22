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


using namespace juce;

void CurveView::paint (Graphics& g)
{
    using namespace xazaui;
    auto b = getLocalBounds().toFloat();
    g.setColour (panel); g.fillRoundedRectangle (b, 4.0f);
    g.setColour (panelEdge); g.drawRoundedRectangle (b, 4.0f, 1.0f);
    const auto r = b.reduced (30.0f, 10.0f).withTrimmedBottom (8.0f);
    const double fLo = 10.0, fHi = 40000.0, range = 18.0;
    auto fx = [&] (double f) { return r.getX() + r.getWidth() * (float) (std::log (f / fLo) / std::log (fHi / fLo)); };
    auto dy = [&] (double db) { return jmap ((float) jlimit (-range, range, db), (float) -range, (float) range, r.getBottom(), r.getY()); };
    g.setFont (FontOptions (10.0f));
    for (double f : { 20.0, 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0, 20000.0 })
    {
        g.setColour (panelEdge); g.drawVerticalLine ((int) fx (f), r.getY(), r.getBottom());
        g.setColour (dim.withAlpha (0.7f));
        g.drawText (f >= 1000.0 ? String ((int) (f / 1000.0)) + "k" : String ((int) f), (int) fx (f) - 15, (int) r.getBottom() + 1, 30, 10, Justification::centred);
    }
    for (double db = -18.0; db <= 18.0; db += 6.0)
    {
        g.setColour (db == 0.0 ? dim.withAlpha (0.5f) : panelEdge); g.drawHorizontalLine ((int) dy (db), r.getX(), r.getRight());
        g.setColour (dim.withAlpha (0.7f)); g.drawText (String ((int) db), (int) r.getX() - 28, (int) dy (db) - 6, 24, 12, Justification::centredRight);
    }
    const auto p = proc.readParams();
    const double fs = proc.sampleRateForUi();
    auto path = [&] (int set)
    {
        Path pa;
        bool first = true;
        for (float x = r.getX(); x <= r.getRight(); x += 1.5f)
        {
            const double f = fLo * std::pow (fHi / fLo, (x - r.getX()) / r.getWidth());
            if (f > 0.499 * fs) break;
            const auto pt = Point<float> (x, dy (xaza::stq::responseDb (p, set, fs, f)));
            if (first) pa.startNewSubPath (pt); else pa.lineTo (pt);
            first = false;
        }
        return pa;
    };
    if (p.channels != xaza::stq::Channels::Linked) { g.setColour (warn); g.strokePath (path (1), PathStrokeType (2.0f)); }
    g.setColour (green); g.strokePath (path (0), PathStrokeType (2.4f));
    g.setColour (dim);
    const char* legend[] = { "set A on both channels", "green: A = left   amber: B = right", "green: A = mid   amber: B = side" };
    g.drawText (legend[(int) p.channels], r.reduced (6, 2).toNearestInt(), Justification::topRight);
}

StepEqEditor::StepEqEditor (StepEqProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);
    content.addAndMakeVisible (curve);
    const char* names[] = { "HIGH-PASS", "FREQ", "GAIN", "SHAPE", "FREQ", "GAIN", "BANDWIDTH", "FREQ", "GAIN", "BANDWIDTH", "FREQ", "GAIN", "BANDWIDTH", "FREQ", "GAIN", "SHAPE", "LOW-PASS" };
    for (size_t i = 0; i < StepEqProcessor::setControls().size(); ++i)
    {
        auto k = std::make_unique<Knob>();
        k->slider.setTextBoxStyle (Slider::TextBoxBelow, false, 76, 16);
        k->label.setText (names[i], dontSendNotification);
        k->label.setJustificationType (Justification::centred);
        k->label.setFont (FontOptions (10.0f, Font::bold));
        content.addAndMakeVisible (k->slider);
        content.addAndMakeVisible (k->label);
        knobs.push_back (std::move (k));
    }
    output.slider.setTextBoxStyle (Slider::TextBoxBelow, false, 76, 16);
    output.label.setText ("OUTPUT", dontSendNotification);
    output.label.setJustificationType (Justification::centred);
    output.label.setFont (FontOptions (10.0f, Font::bold));
    content.addAndMakeVisible (output.slider); content.addAndMakeVisible (output.label);
    output.attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.state, "output", output.slider);

    channels.addItemList ({ "Linked", "Dual L/R", "Mid/Side" }, 1);
    qlaw.addItemList ({ "Constant Q", "Proportional Q" }, 1);
    channels.setTooltip ("Linked: set A on both channels. Dual: A = left, B = right. Mid/Side: A = mid, B = side.");
    qlaw.setTooltip ("Proportional Q: bells get narrower as the gain grows (Q x (1 + |gain| / 12)).");
    channelsAtt = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (proc.state, "channels", channels);
    qlawAtt = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (proc.state, "qlaw", qlaw);
    for (auto* b : { &setA, &setB })
    {
        b->setColour (TextButton::buttonColourId, xazaui::panel);
        b->setColour (TextButton::buttonOnColourId, xazaui::greenDim);
        b->setColour (TextButton::textColourOffId, xazaui::dim);
        b->setColour (TextButton::textColourOnId, xazaui::text);
    }
    copy.setColour (TextButton::buttonColourId, xazaui::panel);
    copy.setColour (TextButton::textColourOffId, xazaui::text);
    setA.onClick = [this] { selectSet (0); };
    setB.onClick = [this] { selectSet (1); };
    copy.onClick = [this] { copySet(); };
    copy.setTooltip ("Copy every control of set A to set B.");
    for (Component* c : { (Component*) &channels, (Component*) &qlaw, (Component*) &setA, (Component*) &setB, (Component*) &copy }) content.addAndMakeVisible (c);
    int id = 1;
    for (const auto& fp : StepEqProcessor::factoryPresets()) presets.addItem (fp.name, id++);
    presets.setTextWhenNothingSelected ("Factory presets");
    presets.onChange = [this] { proc.applyFactoryPreset (presets.getSelectedId() - 1); };
    content.addAndMakeVisible (presets);
    selectSet (0);

    setResizable (true, true);
    setResizeLimits (designW * 6 / 10, designH * 6 / 10, designW * 2, designH * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) designW / designH);
    setSize (designW, designH);
    startTimerHz (30);
}

StepEqEditor::~StepEqEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void StepEqEditor::selectSet (int s)
{
    selected = s;
    const auto& ids = StepEqProcessor::setControls();
    for (size_t i = 0; i < ids.size(); ++i)
    {
        knobs[i]->attachment.reset();
        knobs[i]->attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.state, StepEqProcessor::setId (s, ids[i]), knobs[i]->slider);
        knobs[i]->slider.setColour (Slider::rotarySliderFillColourId, s == 0 ? xazaui::green : xazaui::warn);
    }
    setA.setToggleState (s == 0, dontSendNotification);
    setB.setToggleState (s == 1, dontSendNotification);
    repaint();
}

void StepEqEditor::copySet()
{
    for (const auto* what : StepEqProcessor::setControls())
        if (auto* a = proc.state.getParameter (StepEqProcessor::setId (0, what)))
            if (auto* b = proc.state.getParameter (StepEqProcessor::setId (1, what)))
            {
                b->beginChangeGesture(); b->setValueNotifyingHost (a->getValue()); b->endChangeGesture();
            }
}

void StepEqEditor::resized()
{
    content.setBounds (0, 0, designW, designH);
    content.setTransform (AffineTransform::scale ((float) getWidth() / designW, (float) getHeight() / designH));

    auto header = Rectangle<int> (0, 0, designW, 56).reduced (16, 13);
    presets.setBounds (header.removeFromRight (190));
    header.removeFromRight (10);
    qlaw.setBounds (header.removeFromRight (130));
    header.removeFromRight (8);
    channels.setBounds (header.removeFromRight (110));
    header.removeFromRight (14);
    copy.setBounds (header.removeFromRight (96));
    header.removeFromRight (6);
    setB.setBounds (header.removeFromRight (34));
    header.removeFromRight (4);
    setA.setBounds (header.removeFromRight (34));

    auto body = Rectangle<int> (0, 56, designW, designH - 56).reduced (16, 8);
    curve.setBounds (body.removeFromTop (150));
    body.removeFromTop (8);
    knobArea = body;
    auto inner = body.reduced (6, 4);
    inner.removeFromTop (18);   // section titles
    const int cols = 8, cw = inner.getWidth() / cols, rh = inner.getHeight() / 3;
    auto cell = [&] (int col, int row) { return Rectangle<int> (inner.getX() + col * cw, inner.getY() + row * rh, cw, rh).reduced (6, 2); };
    auto place = [] (Knob& k, Rectangle<int> r) { k.label.setBounds (r.removeFromTop (13)); k.slider.setBounds (r); };
    // columns: HPF | low shelf | low | mid | high | high shelf | LPF | output
    const int layout[17][2] = { { 0, 0 }, { 1, 0 }, { 1, 1 }, { 1, 2 }, { 2, 0 }, { 2, 1 }, { 2, 2 }, { 3, 0 }, { 3, 1 }, { 3, 2 }, { 4, 0 }, { 4, 1 }, { 4, 2 }, { 5, 0 }, { 5, 1 }, { 5, 2 }, { 6, 0 } };
    for (size_t i = 0; i < knobs.size(); ++i) place (*knobs[i], cell (layout[i][0], layout[i][1]));
    place (output, cell (7, 0));
}

void StepEqEditor::timerCallback()
{
    auto& m = proc.meters();
    auto fall = [] (float current, float v) { return v >= current ? v : jmax (v, current - 1.5f); };
    inPeak = fall (inPeak, m.inPeakDb.load());
    outPk = fall (outPk, m.outPeakDb.load());
    curve.repaint();
    repaint (knobArea);
}

void StepEqEditor::paint (Graphics& g)
{
    using namespace xazaui;
    g.fillAll (background);
    g.addTransform (content.getTransform());

    g.setColour (text); g.setFont (FontOptions (19.0f, Font::bold));
    g.drawText ("XAZA STEP EQ", 16, 8, 340, 24, Justification::centredLeft);
    g.setColour (green); g.setFont (FontOptions (10.0f));
    g.drawText ("XAZAINSPAIN AUDIO TECHNOLOGIES", 16, 30, 300, 14, Justification::centredLeft);
    g.setColour (panelEdge); g.drawHorizontalLine (56, 0.0f, (float) designW);

    g.setColour (panel); g.fillRoundedRectangle (knobArea.toFloat(), 4.0f);
    g.setColour (panelEdge); g.drawRoundedRectangle (knobArea.toFloat(), 4.0f, 1.0f);
    auto inner = knobArea.reduced (6, 4);
    auto titles = inner.removeFromTop (18);
    const int cw = inner.getWidth() / 8;
    const char* sec[] = { "FILTER", "LOW SHELF", "LOW", "MID", "HIGH", "HIGH SHELF", "FILTER", "OUTPUT" };
    g.setFont (FontOptions (11.0f, Font::bold));
    for (int c = 0; c < 8; ++c)
    {
        g.setColour (c == 7 ? dim : (selected == 0 ? green : warn));
        g.drawText (sec[c], titles.getX() + c * cw, titles.getY(), cw, 16, Justification::centred);
        if (c > 0) { g.setColour (panelEdge); g.drawVerticalLine (inner.getX() + c * cw, (float) titles.getY() + 2.0f, (float) inner.getBottom() - 2.0f); }
    }

    // peak readouts in the output column
    const int rh = inner.getHeight() / 3;
    auto s = Rectangle<int> (inner.getX() + 7 * cw, inner.getY() + rh, cw, 2 * rh).reduced (10, 6);
    auto line = [&] (const String& name, float value)
    {
        auto r = s.removeFromTop (34);
        g.setColour (dim); g.setFont (FontOptions (10.0f, Font::bold)); g.drawText (name, r.removeFromTop (13), Justification::centredLeft);
        g.setColour (value > -0.1f ? red : text); g.setFont (FontOptions (14.0f, Font::bold));
        g.drawText (value <= -119.0f ? String ("-inf") : String (value, 1) + " dBFS", r, Justification::centredLeft);
    };
    line ("IN PEAK", inPeak);
    line ("OUT PEAK", outPk);
    g.setColour (dim); g.setFont (FontOptions (10.0f, Font::bold)); g.drawText ("LATENCY 0", s.removeFromTop (14), Justification::centredLeft);
    g.drawText ("EDITING SET " + String (selected == 0 ? "A" : "B"), s.removeFromTop (14), Justification::centredLeft);
}
