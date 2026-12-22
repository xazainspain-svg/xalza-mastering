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
    const double top = jmax (1.0, std::ceil (s.decaySec * jmax (1.0f, s.lowMult) * 1.25));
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
        const float y = yOf (xaza::drv::ReverbEngine::rt60At (s, hz, fs));
        if (! started) { path.startNewSubPath (x, y); fill.startNewSubPath (x, p.getBottom()); started = true; }
        else path.lineTo (x, y);
        fill.lineTo (x, y);
    }
    fill.lineTo (p.getRight(), p.getBottom()); fill.closeSubPath();
    g.setColour (green.withAlpha (0.14f)); g.fillPath (fill);
    g.setColour (green); g.strokePath (path, PathStrokeType (2.0f));
    g.setColour (text); g.setFont (FontOptions (13.0f, Font::bold));
    g.drawText ("RT60 1 kHz " + String (xaza::drv::ReverbEngine::rt60At (s, 1000.0, fs), 2) + " s", p.reduced (10, 6).removeFromTop (18).toNearestInt(), Justification::topRight);
}

void EarlyView::paint (Graphics& g)
{
    using namespace xazaui;
    const auto all = getLocalBounds().toFloat();
    g.setColour (panel); g.fillRoundedRectangle (all, 4.0f);
    g.setColour (panelEdge); g.drawRoundedRectangle (all, 4.0f, 1.0f);
    g.setColour (dim); g.setFont (FontOptions (11.0f, Font::bold));
    g.drawText ("EARLY REFLECTIONS - image-source model (L up / R down) + LATE ENVELOPE", all.reduced (12.0f, 8.0f).removeFromTop (16).toNearestInt(), Justification::centredLeft);
    const auto p = all.reduced (12.0f, 8.0f).withTrimmedTop (22.0f).withTrimmedLeft (10.0f).withTrimmedBottom (14.0f);
    g.setColour (background); g.fillRect (p);
    const auto s = proc.settings();
    const auto refl = xaza::drv::ReverbEngine::earlyReflections (s.space, s.size);
    const double lateStart = s.predelayMs + xaza::drv::detail::kLineMs[(int) s.space] * jlimit (0.5f, 2.0f, s.size);
    const double span = jmax (150.0, jmin (400.0, jmax (refl.empty() ? 0.0 : refl.back().delaySec * 1000.0, lateStart) + 60.0));
    auto xOf = [&] (double ms) { return p.getX() + (float) (ms / span) * p.getWidth(); };
    g.setFont (FontOptions (10.0f));
    for (double ms = 0; ms <= span; ms += span > 250 ? 50.0 : 25.0)
    {
        const float x = xOf (ms);
        g.setColour (panelEdge); g.drawVerticalLine ((int) x, p.getY(), p.getBottom());
        g.setColour (dim); g.drawText (String ((int) ms) + " ms", (int) x + 2, (int) p.getBottom(), 50, 14, Justification::centredLeft);
    }
    const float cy = p.getCentreY(), hh = p.getHeight() * 0.45f;
    g.setColour (panelEdge.brighter (0.3f)); g.drawHorizontalLine ((int) cy, p.getX(), p.getRight());
    g.setColour (text); g.fillRect (xOf (0) - 1.0f, cy - hh, 2.0f, 2 * hh);   // direct sound
    float gmax = 1e-6f;
    for (const auto& r : refl) gmax = jmax (gmax, std::abs (r.gainL), std::abs (r.gainR));
    const float eg = jlimit (0.0f, 1.0f, s.earlyLevel);
    for (const auto& r : refl)
    {
        const float x = xOf (r.delaySec * 1000.0);
        if (x > p.getRight()) continue;
        const float hl = std::abs (r.gainL) / gmax * hh * (0.15f + 0.85f * eg), hr = std::abs (r.gainR) / gmax * hh * (0.15f + 0.85f * eg);
        g.setColour (erColour);
        g.fillRect (x - 1.0f, cy - hl, 2.0f, hl);
        g.fillRect (x - 1.0f, cy, 2.0f, hr);
    }
    // late envelope (dB scale -60..0 mapped to the half height), from predelay + shortest line
    Path env; bool envStarted = false;
    const float late = jlimit (0.0f, 1.0f, s.lateLevel);
    for (float x = xOf (lateStart); x <= p.getRight(); x += 2.0f)
    {
        const double t = ((x - p.getX()) / p.getWidth() * span - lateStart) * 0.001;
        const double build = 1.0 - std::exp (-t / 0.03);
        const double db = 20 * std::log10 (jmax (1e-6, build * late)) - 60.0 * t / jmax (0.1f, s.decaySec);
        const float y = cy - (float) jlimit (0.0, 1.0, (db + 60.0) / 60.0) * hh * 0.9f;
        if (! envStarted) { env.startNewSubPath (x, y); envStarted = true; } else env.lineTo (x, y);
    }
    g.setColour (green); g.strokePath (env, PathStrokeType (1.6f));
    g.setColour (dim);
    g.drawText (String ((int) refl.size()) + " image sources (orders 1-2)", p.reduced (8).toNearestInt(), Justification::bottomRight);
}

DenseReverbEditor::DenseReverbEditor (DenseReverbProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);
    content.addAndMakeVisible (decayView);
    content.addAndMakeVisible (earlyView);
    setupChoice (space, "SPACE", "Room model: sets the image-source room dimensions and the delay network lengths.", "space");
    setupKnob (decay, "DECAY", "Reverb time (RT60) in the mid band.", "decay", xazaui::green);
    setupKnob (predelay, "PREDELAY", "Delay before the late reverb (early reflections keep their geometric timing).", "predelay", erColour);
    setupKnob (size, "SIZE", "Scales the room and the delay lengths.", "size", xazaui::green);
    setupKnob (diffusion, "DIFFUSION", "Input all-pass diffusion: low = grainy onset, high = smooth.", "diffusion", xazaui::green);
    setupKnob (lowMult, "LOW DECAY", "Decay time below Low Freq relative to Decay.", "lowMult", loColour);
    setupKnob (lowFreq, "LOW FREQ", "Crossover of the low decay band.", "lowFreq", loColour);
    setupKnob (highMult, "HIGH DECAY", "Decay time above High Freq relative to Decay.", "highMult", loColour);
    setupKnob (highFreq, "HIGH FREQ", "Crossover of the high decay band.", "highFreq", loColour);
    setupKnob (modulation, "MODULATION", "Random delay modulation: smooths ringing in long tails.", "modulation", modColour);
    setupKnob (early, "EARLY", "Level of the early reflections.", "early", erColour);
    setupKnob (late, "LATE", "Level of the late reverb.", "late", modColour);
    setupKnob (width, "WIDTH", "Stereo width of the reverb (0 % = mono).", "width", modColour);
    setupKnob (mix, "MIX", "Dry/wet balance. 0 % = input unchanged.", "mix", xazaui::green);
    setupKnob (output, "OUTPUT", "Output level.", "output", xazaui::dim);
    int id = 1;
    for (const auto& fp : DenseReverbProcessor::factoryPresets()) presets.addItem (fp.name, id++);
    presets.setTextWhenNothingSelected ("Factory presets");
    presets.onChange = [this] { proc.applyFactoryPreset (presets.getSelectedId() - 1); };
    content.addAndMakeVisible (presets);
    setResizable (true, true);
    setResizeLimits (designW * 6 / 10, designH * 6 / 10, designW * 2, designH * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) designW / designH);
    setSize (designW, designH);
    startTimerHz (20);
}

DenseReverbEditor::~DenseReverbEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void DenseReverbEditor::setupKnob (Knob& k, const char* name, const char* tip, const String& paramId, Colour c)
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

void DenseReverbEditor::setupChoice (Choice& c, const char* name, const char* tip, const String& paramId)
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

void DenseReverbEditor::resized()
{
    content.setBounds (0, 0, designW, designH);
    content.setTransform (AffineTransform::scale ((float) getWidth() / designW, (float) getHeight() / designH));
    auto header = Rectangle<int> (0, 0, designW, 56).reduced (16, 12);
    presets.setBounds (header.removeFromRight (200));
    header.removeFromRight (20);
    space.box.setBounds (header.removeFromRight (140)); space.label.setBounds (header.removeFromRight (56));
    auto body = Rectangle<int> (0, 56, designW, designH - 56).reduced (16, 10);
    auto bottom = body.removeFromBottom (210);
    body.removeFromBottom (8);
    decayView.setBounds (body.removeFromLeft (body.getWidth() * 55 / 100));
    body.removeFromLeft (10);
    earlyView.setBounds (body);
    spaceArea = bottom.removeFromLeft (336); bottom.removeFromLeft (10);
    toneArea = bottom.removeFromLeft (336); bottom.removeFromLeft (10);
    motionArea = bottom.removeFromLeft (336); bottom.removeFromLeft (10);
    outArea = bottom;
    auto place = [] (Knob& k, Rectangle<int> r) { r = r.reduced (2, 0); k.label.setBounds (r.removeFromTop (14)); k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, juce::jmin (74, r.getWidth()), 18); k.slider.setBounds (r); };
    auto row = [&] (Rectangle<int> a, std::initializer_list<Knob*> ks)
    {
        a = a.reduced (8, 8); a.removeFromTop (24); a = a.removeFromTop (150);
        const int w = a.getWidth() / (int) ks.size();
        for (auto* k : ks) place (*k, a.removeFromLeft (w));
    };
    row (spaceArea, { &decay, &predelay, &size, &diffusion });
    row (toneArea, { &lowMult, &lowFreq, &highMult, &highFreq });
    row (motionArea, { &modulation, &early, &late, &width });
    row (outArea, { &mix, &output });
}

void DenseReverbEditor::timerCallback()
{
    decayView.repaint();
    earlyView.repaint();
    repaint (outArea.transformedBy (content.getTransform()));
}

void DenseReverbEditor::paint (Graphics& g)
{
    using namespace xazaui;
    g.fillAll (background);
    g.addTransform (content.getTransform());
    g.setColour (text); g.setFont (FontOptions (19.0f, Font::bold));
    g.drawText ("XAZA DENSE REVERB", 16, 8, 340, 24, Justification::centredLeft);
    g.setColour (green); g.setFont (FontOptions (10.0f));
    g.drawText ("XAZAINSPAIN AUDIO TECHNOLOGIES", 16, 30, 300, 14, Justification::centredLeft);
    g.setColour (panelEdge); g.drawHorizontalLine (56, 0.0f, (float) designW);
    const std::pair<Rectangle<int>, const char*> groups[] = { { spaceArea, "SPACE" }, { toneArea, "DECAY BANDS" }, { motionArea, "MOTION / LEVELS" }, { outArea, "OUTPUT" } };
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
