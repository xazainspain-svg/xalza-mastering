#include "PluginEditor.h"

using namespace juce;



using namespace juce;

void CurveView::paint (Graphics& g)
{
    using namespace xazaui;
    XAZA_SCREEN;
    auto b = getLocalBounds().toFloat();
    screenBox (g, b);
    const auto r = b.reduced (30.0f, 10.0f).withTrimmedBottom (8.0f);
    const double fLo = 10.0, fHi = 40000.0, range = 18.0;
    auto fx = [&] (double f) { return r.getX() + r.getWidth() * (float) (std::log (f / fLo) / std::log (fHi / fLo)); };
    auto dy = [&] (double db) { return jmap ((float) jlimit (-range, range, db), (float) -range, (float) range, r.getBottom(), r.getY()); };
    g.setFont (xazaui::uiFont (10.0f));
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
    xazaui::strokeTrace (g, path (0), green, 2.4f);
    g.setColour (dim);
    const char* legend[] = { "set A on both channels", "*A = left*   *B = right*", "*A = mid*   *B = side*" };
    xazaui::keyText (g, legend[(int) p.channels], r.reduced (6, 2), Justification::topRight, { green, warn });
}

StepEqEditor::StepEqEditor (StepEqProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);
    content.addAndMakeVisible (visual);
    content.addAndMakeVisible (assist);
    content.addAndMakeVisible (curve);
    const char* names[] = { "HIGH-PASS", "FREQ", "GAIN", "SHAPE", "FREQ", "GAIN", "BANDWIDTH", "FREQ", "GAIN", "BANDWIDTH", "FREQ", "GAIN", "BANDWIDTH", "FREQ", "GAIN", "SHAPE", "LOW-PASS" };
    for (size_t i = 0; i < StepEqProcessor::setControls().size(); ++i)
    {
        auto k = std::make_unique<Knob>();
        k->slider.setTextBoxStyle (Slider::TextBoxBelow, false, 76, 16);
        k->label.setText (names[i], dontSendNotification);
        k->label.setJustificationType (Justification::centred);
        k->label.setFont (xazaui::uiFont (10.0f, Font::bold));
        content.addAndMakeVisible (k->slider);
        content.addAndMakeVisible (k->label);
        knobs.push_back (std::move (k));
    }
    output.slider.setTextBoxStyle (Slider::TextBoxBelow, false, 76, 16);
    output.label.setText ("OUTPUT", dontSendNotification);
    output.label.setJustificationType (Justification::centred);
    output.label.setFont (xazaui::uiFont (10.0f, Font::bold));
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

    content.sendLookAndFeelChange();   // value boxes are created before the skin is known
    setResizable (true, true);
    setResizeLimits (fullW * 6 / 10, fullH * 6 / 10, fullW * 2, fullH * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) fullW / fullH);
    setSize (fullW, fullH);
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
    content.setBounds (0, 0, fullW, fullH);
    assist.setBounds ({});   // not part of the arrangement
    content.setTransform (AffineTransform::scale ((float) getWidth() / fullW, (float) getHeight() / fullH));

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
    visual.place (content, Rectangle<int> (0, 56, designW, designH - 56).reduced (16, 8), { &knobArea });
    assist.place (16, fullH - assist.height, fullW - 32);
}

void StepEqEditor::timerCallback()
{
    auto& m = proc.meters();
    auto fall = [] (float current, float v) { return v >= current ? v : jmax (v, current - 1.5f); };
    inPeak = fall (inPeak, m.inPeakDb.load());
    outPk = fall (outPk, m.outPeakDb.load());
    curve.repaint();
    repaint (knobArea.transformedBy (content.getTransform()));
}

void StepEqEditor::paint (Graphics& g)
{
    using namespace xazaui;
    g.addTransform (content.getTransform());
    lnf.paintFace (g, content, fullW, fullH);

    panelBox (g, knobArea.toFloat());
    auto inner = knobArea.reduced (6, 4);
    auto titles = inner.removeFromTop (18);
    const int cw = inner.getWidth() / 8;
    const char* sec[] = { "FILTER", "LOW SHELF", "LOW", "MID", "HIGH", "HIGH SHELF", "FILTER", "OUTPUT" };
    g.setFont (xazaui::uiFont (11.0f, Font::bold));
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
        g.setColour (dim); g.setFont (xazaui::uiFont (10.0f, Font::bold)); g.drawText (name, r.removeFromTop (13), Justification::centredLeft);
        g.setColour (value > -0.1f ? red : text); g.setFont (xazaui::uiFont (14.0f, Font::bold));
        g.drawText (value <= -119.0f ? String ("-inf") : String (value, 1) + " dBFS", r, Justification::centredLeft);
    };
    line ("IN PEAK", inPeak);
    line ("OUT PEAK", outPk);
    g.setColour (dim); g.setFont (xazaui::uiFont (10.0f, Font::bold)); g.drawText ("LATENCY 0", s.removeFromTop (14), Justification::centredLeft);
    g.drawText ("EDITING SET " + String (selected == 0 ? "A" : "B"), s.removeFromTop (14), Justification::centredLeft);
}
