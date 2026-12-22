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
const juce::Colour loColour (0xffe0b341), erColour (0xff4fb3e8), modColour (0xffb98cf0);
}

using namespace juce;

void DecayView::paint (Graphics& g)
{
    using namespace xazaui;
    const auto all = getLocalBounds().toFloat();
    g.setColour (panel); g.fillRoundedRectangle (all, 4.0f);
    g.setColour (panelEdge); g.drawRoundedRectangle (all, 4.0f, 1.0f);
    g.setColour (dim); g.setFont (FontOptions (11.0f, Font::bold));
    g.drawText ("DECAY TIME (RT60) vs FREQUENCY - predicted from the loop filters", all.reduced (12.0f, 8.0f).removeFromTop (16).toNearestInt(), Justification::centredLeft);
    const auto p = all.reduced (12.0f, 8.0f).withTrimmedTop (22.0f).withTrimmedLeft (40.0f).withTrimmedBottom (14.0f);
    g.setColour (background); g.fillRect (p);
    const auto s = proc.settings();
    const double fs = proc.rate(), fmax = jmin (20000.0, 0.45 * fs), lmin = std::log (20.0), lmax = std::log (fmax);
    const double top = jmax (1.0, std::ceil (jmax (s.midDecay, s.bassDecay) * 1.25));
    auto xOf = [&] (double hz) { return p.getX() + (float) ((std::log (hz) - lmin) / (lmax - lmin)) * p.getWidth(); };
    auto yOf = [&] (double t) { return p.getBottom() - (float) jlimit (0.0, 1.0, t / top) * p.getHeight(); };
    g.setFont (FontOptions (10.0f));
    for (double hz : { 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0, 20000.0 })
    {
        if (hz > fmax) continue;
        const float x = xOf (hz);
        g.setColour (panelEdge); g.drawVerticalLine ((int) x, p.getY(), p.getBottom());
        g.setColour (dim); g.drawText (hz >= 1000 ? String (hz / 1000, 0) + "k" : String ((int) hz), (int) x - 20, (int) p.getBottom(), 40, 14, Justification::centred);
    }
    const double step = top > 10 ? 5.0 : top > 4 ? 1.0 : 0.5;
    for (double t = 0; t <= top + 1e-9; t += step)
    {
        const float y = yOf (t);
        g.setColour (panelEdge); g.drawHorizontalLine ((int) y, p.getX(), p.getRight());
        g.setColour (dim); g.drawText (String (t, step < 1 ? 1 : 0) + " s", (int) p.getX() - 40, (int) y - 7, 36, 14, Justification::centredRight);
    }
    Path path, fill; bool started = false;
    for (float x = p.getX(); x <= p.getRight(); x += 2.0f)
    {
        const double hz = std::exp (lmin + (x - p.getX()) / p.getWidth() * (lmax - lmin));
        const float y = yOf (xaza::vdr::VintageEngine::rt60At (s, hz, fs));
        if (! started) { path.startNewSubPath (x, y); fill.startNewSubPath (x, p.getBottom()); started = true; }
        else path.lineTo (x, y);
        fill.lineTo (x, y);
    }
    fill.lineTo (p.getRight(), p.getBottom()); fill.closeSubPath();
    g.setColour (green.withAlpha (0.14f)); g.fillPath (fill);
    g.setColour (green); g.strokePath (path, PathStrokeType (2.0f));
    g.setColour (text); g.setFont (FontOptions (13.0f, Font::bold));
    g.drawText ("RT60 1 kHz " + String (xaza::vdr::VintageEngine::rt60At (s, 1000.0, fs), 2) + " s", p.reduced (10, 6).removeFromTop (18).toNearestInt(), Justification::topRight);
}

void EarlyView::paint (Graphics& g)
{
    using namespace xazaui;
    const auto all = getLocalBounds().toFloat();
    g.setColour (panel); g.fillRoundedRectangle (all, 4.0f);
    g.setColour (panelEdge); g.drawRoundedRectangle (all, 4.0f, 1.0f);
    g.setColour (dim); g.setFont (FontOptions (11.0f, Font::bold));
    g.drawText ("DECAY ENVELOPES - predicted level after the predelay (125 Hz / 1 kHz / 8 kHz)", all.reduced (12.0f, 8.0f).removeFromTop (16).toNearestInt(), Justification::centredLeft);
    const auto p = all.reduced (12.0f, 8.0f).withTrimmedTop (22.0f).withTrimmedLeft (34.0f).withTrimmedBottom (14.0f);
    g.setColour (background); g.fillRect (p);
    const auto s = proc.settings();
    const double fs = proc.rate();
    const double rtMax = jmax (xaza::vdr::VintageEngine::rt60At (s, 125.0, fs), xaza::vdr::VintageEngine::rt60At (s, 1000.0, fs), xaza::vdr::VintageEngine::rt60At (s, 8000.0, fs));
    const double span = jmax (0.5, std::ceil ((rtMax + s.predelayMs * 0.001) * 1.15 * 2.0) / 2.0);
    auto xOf = [&] (double t) { return p.getX() + (float) (t / span) * p.getWidth(); };
    auto yOf = [&] (double db) { return p.getY() + (float) jlimit (0.0, 1.0, -db / 66.0) * p.getHeight(); };
    g.setFont (FontOptions (10.0f));
    const double step = span > 6 ? 1.0 : span > 2 ? 0.5 : 0.25;
    for (double t = 0; t <= span + 1e-9; t += step)
    {
        g.setColour (panelEdge); g.drawVerticalLine ((int) xOf (t), p.getY(), p.getBottom());
        g.setColour (dim); g.drawText (String (t, 2) + " s", (int) xOf (t) + 2, (int) p.getBottom(), 50, 14, Justification::centredLeft);
    }
    for (double db = 0; db >= -60; db -= 20)
    {
        g.setColour (panelEdge); g.drawHorizontalLine ((int) yOf (db), p.getX(), p.getRight());
        g.setColour (dim); g.drawText (String ((int) db), (int) p.getX() - 32, (int) yOf (db) - 7, 28, 14, Justification::centredRight);
    }
    const double t0 = s.predelayMs * 0.001;
    const std::pair<double, Colour> bands[] = { { 125.0, loColour }, { 1000.0, green }, { 8000.0, erColour } };
    int row = 0;
    g.setFont (FontOptions (12.0f, Font::bold));
    for (const auto& [hz, col] : bands)
    {
        const double rt = xaza::vdr::VintageEngine::rt60At (s, hz, fs);
        g.setColour (col); g.drawLine (xOf (t0), yOf (0.0), xOf (t0 + rt), yOf (-60.0), 2.0f);
        g.drawText (String (hz >= 1000 ? String (hz / 1000, 0) + " kHz" : String ((int) hz) + " Hz") + "  RT60 " + String (rt, 2) + " s",
                    (int) p.getRight() - 190, (int) p.getY() + 8 + 18 * row++, 180, 16, Justification::centredRight);
    }
}

VintageVerbEditor::VintageVerbEditor (VintageVerbProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);
    content.addAndMakeVisible (decayView);
    content.addAndMakeVisible (earlyView);
    setupChoice (program, "PROGRAM", "Ring lengths, diffusion and density of each room type.", "program");
    setupChoice (bits, "BITS", "Word-length reduction of the reverb output (plain rounding, no dither): grain of early digital units.", "bits");
    setupKnob (midDecay, "MID DECAY", "RT60 above the crossover.", "midDecay", xazaui::green);
    setupKnob (bassDecay, "BASS DECAY", "RT60 below the crossover.", "bassDecay", loColour);
    setupKnob (crossover, "CROSSOVER", "Split between bass and mid decay.", "crossover", loColour);
    setupKnob (trebleCut, "TREBLE CUT", "Low-pass inside the loop: highs die out sooner.", "trebleCut", loColour);
    setupKnob (predelay, "PREDELAY", "Delay before the reverb.", "predelay", erColour);
    setupKnob (diffusion, "DIFFUSION", "Input and ring all-pass amount: low = grainy, high = smooth.", "diffusion", xazaui::green);
    setupKnob (depth, "DEPTH", "Random delay modulation in the ring (chorus-like tail).", "depth", modColour);
    setupKnob (bandwidth, "BANDWIDTH", "Steep low-pass on the reverb input and output, like a converter of an early unit.", "bandwidth", modColour);
    setupKnob (width, "WIDTH", "Stereo width of the reverb (0 % = mono).", "width", modColour);
    setupKnob (mix, "MIX", "Dry/wet balance. 0 % = input unchanged.", "mix", xazaui::green);
    setupKnob (output, "OUTPUT", "Output level.", "output", xazaui::dim);
    int id = 1;
    for (const auto& fp : VintageVerbProcessor::factoryPresets()) presets.addItem (fp.name, id++);
    presets.setTextWhenNothingSelected ("Factory presets");
    presets.onChange = [this] { proc.applyFactoryPreset (presets.getSelectedId() - 1); };
    content.addAndMakeVisible (presets);
    setResizable (true, true);
    setResizeLimits (designW * 6 / 10, designH * 6 / 10, designW * 2, designH * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) designW / designH);
    setSize (designW, designH);
    startTimerHz (20);
}

VintageVerbEditor::~VintageVerbEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void VintageVerbEditor::setupKnob (Knob& k, const char* name, const char* tip, const String& paramId, Colour c)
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

void VintageVerbEditor::setupChoice (Choice& c, const char* name, const char* tip, const String& paramId)
{
    if (auto* prm = dynamic_cast<AudioParameterChoice*> (proc.state.getParameter (paramId))) c.box.addItemList (prm->choices, 1);
    c.box.setTooltip (tip);
    c.attachment = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (proc.state, paramId, c.box);
    c.label.setText (name, dontSendNotification);
    c.label.setFont (FontOptions (11.0f, Font::bold));
    c.label.setJustificationType (Justification::centredLeft);
    content.addAndMakeVisible (c.box);
    content.addAndMakeVisible (c.label);
}

void VintageVerbEditor::resized()
{
    content.setBounds (0, 0, designW, designH);
    content.setTransform (AffineTransform::scale ((float) getWidth() / designW, (float) getHeight() / designH));
    auto header = Rectangle<int> (0, 0, designW, 56).reduced (16, 12);
    presets.setBounds (header.removeFromRight (200));
    header.removeFromRight (20);
    bits.box.setBounds (header.removeFromRight (100)); bits.label.setBounds (header.removeFromRight (44));
    header.removeFromRight (16);
    program.box.setBounds (header.removeFromRight (150)); program.label.setBounds (header.removeFromRight (76));
    auto body = Rectangle<int> (0, 56, designW, designH - 56).reduced (16, 10);
    auto bottom = body.removeFromBottom (210);
    body.removeFromBottom (8);
    decayView.setBounds (body.removeFromLeft (body.getWidth() * 55 / 100));
    body.removeFromLeft (10);
    earlyView.setBounds (body);
    spaceArea = bottom.removeFromLeft (300); bottom.removeFromLeft (10);
    toneArea = bottom.removeFromLeft (400); bottom.removeFromLeft (10);
    motionArea = bottom.removeFromLeft (300); bottom.removeFromLeft (10);
    outArea = bottom;
    auto place = [] (Knob& k, Rectangle<int> r) { r = r.reduced (2, 0); k.label.setBounds (r.removeFromTop (14)); k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, juce::jmin (74, r.getWidth()), 18); k.slider.setBounds (r); };
    auto row = [&] (Rectangle<int> a, std::initializer_list<Knob*> ks)
    {
        a = a.reduced (8, 8); a.removeFromTop (24); a = a.removeFromTop (150);
        const int w = a.getWidth() / (int) ks.size();
        for (auto* k : ks) place (*k, a.removeFromLeft (w));
    };
    row (spaceArea, { &predelay, &diffusion, &depth });
    row (toneArea, { &midDecay, &bassDecay, &crossover, &trebleCut });
    row (motionArea, { &bandwidth, &width });
    row (outArea, { &mix, &output });
}

void VintageVerbEditor::timerCallback()
{
    decayView.repaint();
    earlyView.repaint();
    repaint (outArea.transformedBy (content.getTransform()));
}

void VintageVerbEditor::paint (Graphics& g)
{
    using namespace xazaui;
    g.fillAll (background);
    g.addTransform (content.getTransform());
    g.setColour (text); g.setFont (FontOptions (19.0f, Font::bold));
    g.drawText ("XAZA VINTAGE VERB", 16, 8, 340, 24, Justification::centredLeft);
    g.setColour (green); g.setFont (FontOptions (10.0f));
    g.drawText ("XAZAINSPAIN AUDIO TECHNOLOGIES", 16, 30, 300, 14, Justification::centredLeft);
    g.setColour (panelEdge); g.drawHorizontalLine (56, 0.0f, (float) designW);
    const std::pair<Rectangle<int>, const char*> groups[] = { { spaceArea, "ROOM" }, { toneArea, "DECAY" }, { motionArea, "CONVERTER / IMAGE" }, { outArea, "OUTPUT" } };
    const Colour gc[] = { green, loColour, modColour, dim };
    int i = 0;
    for (const auto& [a, name] : groups)
    {
        g.setColour (panel); g.fillRoundedRectangle (a.toFloat(), 4.0f);
        g.setColour (gc[i].withAlpha (0.6f)); g.drawRoundedRectangle (a.toFloat(), 4.0f, 1.0f);
        g.setColour (gc[i]); g.setFont (FontOptions (11.0f, Font::bold));
        g.drawText (name, a.reduced (10, 6).removeFromTop (14), Justification::centredLeft);
        ++i;
    }
    g.setColour (dim); g.setFont (FontOptions (11.0f));
    g.drawText ("Latency 0  |  out " + String (proc.wetLevelDb(), 1) + " dBFS", outArea.reduced (10, 8).removeFromBottom (16), Justification::centredLeft);
}
