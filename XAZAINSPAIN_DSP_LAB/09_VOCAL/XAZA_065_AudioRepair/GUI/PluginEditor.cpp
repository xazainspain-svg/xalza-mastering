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
const juce::Colour inColour (0xff8a939b), noiseColour (0xffe0b341), clipColour (0xffe07a4b), clickColour (0xff4fb3e8), humColour (0xffb98cf0);
}

using namespace juce;

void SpectrumView::update()
{
    const auto& e = proc.engineView();
    const size_t nb = e.dispIn.size();
    if (in.size() != nb) { in.assign (nb, -120.0f); out.assign (nb, -120.0f); nz.assign (nb, -120.0f); }
    for (size_t k = 0; k < nb; ++k)
    {
        in[k] += 0.25f * (e.dispIn[k] - in[k]);
        out[k] += 0.25f * (e.dispOut[k] - out[k]);
        nz[k] = e.dispNoise[k];
    }
    repaint();
}

void SpectrumView::paint (Graphics& g)
{
    using namespace xazaui;
    const auto all = getLocalBounds().toFloat();
    g.setColour (panel); g.fillRoundedRectangle (all, 4.0f);
    g.setColour (panelEdge); g.drawRoundedRectangle (all, 4.0f, 1.0f);
    g.setColour (dim); g.setFont (FontOptions (11.0f, Font::bold));
    g.drawText ("SPECTRUM", all.reduced (12.0f, 8.0f).removeFromTop (16).toNearestInt(), Justification::centredLeft);
    const std::pair<Colour, const char*> legend[] = { { inColour, "INPUT" }, { green, "OUTPUT" }, { noiseColour, "NOISE ESTIMATE" } };
    float lx = all.getRight() - 12 - 3 * 130.0f;
    for (const auto& [col, name] : legend)
    {
        g.setColour (col); g.fillRect (lx, all.getY() + 15.0f, 14.0f, 3.0f);
        g.setColour (dim); g.drawText (name, (int) lx + 18, (int) all.getY() + 8, 110, 16, Justification::centredLeft);
        lx += 130.0f;
    }
    const auto p = plotArea();
    g.setColour (background); g.fillRect (p);
    const double fs = proc.engineView().sampleRate(), fmax = fs * 0.5, lmin = std::log (20.0), lmax = std::log (fmax);
    auto xOf = [&] (double hz) { return p.getX() + (float) ((std::log (jmax (20.0, hz)) - lmin) / (lmax - lmin)) * p.getWidth(); };
    const float top = 0.0f, bot = -120.0f;
    auto yOf = [&] (float db) { return p.getY() + (top - jlimit (bot, top, db)) / (top - bot) * p.getHeight(); };
    g.setFont (FontOptions (10.0f));
    for (double hz : { 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0, 20000.0 })
    {
        if (hz >= fmax) continue;
        const float x = xOf (hz);
        g.setColour (panelEdge); g.drawVerticalLine ((int) x, p.getY(), p.getBottom());
        g.setColour (dim); g.drawText (hz >= 1000 ? String (hz / 1000, 0) + "k" : String ((int) hz), (int) x - 20, (int) p.getBottom(), 40, 14, Justification::centred);
    }
    for (float db = 0.0f; db >= bot; db -= 20.0f)
    {
        const float y = yOf (db);
        g.setColour (panelEdge); g.drawHorizontalLine ((int) y, p.getX(), p.getRight());
        g.setColour (dim); g.drawText (String ((int) db), (int) p.getX() - 38, (int) y - 7, 34, 14, Justification::centredRight);
    }
    if (in.size() < 4) return;
    const double binHz = fmax / (double) (in.size() - 1);
    auto curve = [&] (const std::vector<float>& v, bool fill, Colour col, float width)
    {
        Path path; bool started = false;
        for (float x = p.getX(); x <= p.getRight(); x += 1.0f)
        {
            const double hz0 = std::exp (lmin + (x - p.getX()) / p.getWidth() * (lmax - lmin)), hz1 = std::exp (lmin + (x + 1.0f - p.getX()) / p.getWidth() * (lmax - lmin));
            const int k0 = jlimit (1, (int) v.size() - 1, (int) std::floor (hz0 / binHz)), k1 = jlimit (k0, (int) v.size() - 1, (int) std::floor (hz1 / binHz));
            float m = -200.0f; for (int k = k0; k <= k1; ++k) m = jmax (m, v[(size_t) k]);
            const float y = yOf (m + 30.0f);   // fixed display offset so a -40 dBFS white noise floor sits mid-scale
            if (! started) { path.startNewSubPath (x, y); started = true; } else path.lineTo (x, y);
        }
        if (fill)
        {
            Path f = path; f.lineTo (p.getRight(), p.getBottom()); f.lineTo (p.getX(), p.getBottom()); f.closeSubPath();
            g.setColour (col.withAlpha (0.12f)); g.fillPath (f);
        }
        g.setColour (col); g.strokePath (path, PathStrokeType (width));
    };
    curve (in, true, inColour, 1.0f);
    if (proc.hasProfile() || proc.state.getRawParameterValue ("noiseMode")->load() > 0.5f) curve (nz, false, noiseColour, 1.2f);
    curve (out, false, green, 1.6f);
}

AudioRepairEditor::AudioRepairEditor (AudioRepairProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);
    content.addAndMakeVisible (spectrum);
    setupToggle (declipOn, "DE-CLIP", "Redraws runs of samples stuck at the clip level.", "declip");
    setupKnob (clipLevel, "CLIP LEVEL", "Level at which the recording clipped. Runs of 2 or more samples at or above it are redrawn.", "clipLevel", clipColour);
    setupToggle (declickOn, "DE-CLICK", "Finds short impulses with a linear predictor and replaces them by least-squares interpolation.", "declick");
    setupKnob (clickSens, "SENSITIVITY", "Higher finds smaller clicks (and risks touching sharp transients).", "clickSens", clickColour);
    setupToggle (dehumOn, "DE-HUM", "Narrow notches (2 Hz wide) on the mains frequency and its harmonics.", "dehum");
    setupChoice (humFreq, "Mains frequency.", "humFreq");
    setupKnob (humHarm, "HARMONICS", "Number of harmonics notched, including the fundamental.", "humHarm", humColour);
    setupToggle (denoiseOn, "DE-NOISE", "Spectral noise reduction against a learned profile or an adaptive estimate.", "denoise");
    setupKnob (reduction, "REDUCTION", "Maximum attenuation of noise-only bins.", "reduction", noiseColour);
    setupKnob (noiseSens, "THRESHOLD", "Offset of the noise estimate: positive treats more of the signal as noise.", "noiseSens", noiseColour);
    setupChoice (noiseMode, "Learned: uses the profile captured with LEARN. Adaptive: follows the noise floor continuously.", "noiseMode");
    setupToggle (learn, "LEARN", "While on, the input is measured as the noise profile (play a noise-only passage). Output is unchanged while learning.", "learn");
    setupToggle (listen, "LISTEN REMOVED", "Plays only what the repair removes (input minus output).", "listen");
    setupKnob (output, "OUTPUT", "Output level.", "output", xazaui::dim);
    clearProfile.onClick = [this] { proc.requestClearProfile(); };
    clearProfile.setTooltip ("Forgets the learned noise profile.");
    resetCount.onClick = [this] { proc.resetCounters(); };
    resetCount.setTooltip ("Sets the repair counters to zero.");
    for (auto* b : { &clearProfile, &resetCount })
    {
        b->setColour (TextButton::buttonColourId, xazaui::panel);
        b->setColour (TextButton::textColourOffId, xazaui::text);
        content.addAndMakeVisible (*b);
    }
    int id = 1;
    for (const auto& fp : AudioRepairProcessor::factoryPresets()) presets.addItem (fp.name, id++);
    presets.setTextWhenNothingSelected ("Factory presets");
    presets.onChange = [this] { proc.applyFactoryPreset (presets.getSelectedId() - 1); };
    content.addAndMakeVisible (presets);
    setResizable (true, true);
    setResizeLimits (designW * 6 / 10, designH * 6 / 10, designW * 2, designH * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) designW / designH);
    setSize (designW, designH);
    startTimerHz (30);
}

AudioRepairEditor::~AudioRepairEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void AudioRepairEditor::setupKnob (Knob& k, const char* name, const char* tip, const String& paramId, Colour c)
{
    k.slider.setTextBoxStyle (Slider::TextBoxBelow, false, 70, 18);
    k.slider.setTooltip (tip);
    k.slider.setColour (Slider::rotarySliderFillColourId, c);
    k.label.setText (name, dontSendNotification);
    k.label.setJustificationType (Justification::centred);
    k.label.setFont (FontOptions (11.0f, Font::bold));
    k.attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.state, paramId, k.slider);
    content.addAndMakeVisible (k.slider);
    content.addAndMakeVisible (k.label);
}

void AudioRepairEditor::setupToggle (Toggle& t, const char* txt, const char* tip, const String& paramId)
{
    t.button.setButtonText (txt);
    t.button.setTooltip (tip);
    t.attachment = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.state, paramId, t.button);
    content.addAndMakeVisible (t.button);
}

void AudioRepairEditor::setupChoice (Choice& c, const char* tip, const String& paramId)
{
    if (auto* prm = dynamic_cast<AudioParameterChoice*> (proc.state.getParameter (paramId))) c.box.addItemList (prm->choices, 1);
    c.box.setTooltip (tip);
    c.attachment = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (proc.state, paramId, c.box);
    content.addAndMakeVisible (c.box);
}

void AudioRepairEditor::resized()
{
    content.setBounds (0, 0, designW, designH);
    content.setTransform (AffineTransform::scale ((float) getWidth() / designW, (float) getHeight() / designH));
    auto header = Rectangle<int> (0, 0, designW, 56).reduced (16, 12);
    presets.setBounds (header.removeFromRight (200));
    header.removeFromRight (16);
    listen.button.setBounds (header.removeFromRight (150));
    auto body = Rectangle<int> (0, 56, designW, designH - 56).reduced (16, 10);
    auto bottom = body.removeFromBottom (250);
    body.removeFromBottom (8);
    spectrum.setBounds (body);
    clipArea = bottom.removeFromLeft (190); bottom.removeFromLeft (10);
    clickArea = bottom.removeFromLeft (190); bottom.removeFromLeft (10);
    humArea = bottom.removeFromLeft (200); bottom.removeFromLeft (10);
    noiseArea = bottom.removeFromLeft (350); bottom.removeFromLeft (10);
    outArea = bottom;
    auto place = [] (Knob& k, Rectangle<int> r) { r = r.reduced (2, 0); k.label.setBounds (r.removeFromTop (14)); k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, juce::jmin (70, r.getWidth()), 18); k.slider.setBounds (r); };
    auto inner = [] (Rectangle<int> a) { a = a.reduced (10, 8); a.removeFromTop (22); return a; };
    { auto a = inner (clipArea); declipOn.button.setBounds (a.removeFromTop (28)); a.removeFromTop (8); place (clipLevel, a.removeFromTop (120)); }
    { auto a = inner (clickArea); declickOn.button.setBounds (a.removeFromTop (28)); a.removeFromTop (8); place (clickSens, a.removeFromTop (120)); a.removeFromTop (34); resetCount.setBounds (a.removeFromTop (26).withSizeKeepingCentre (130, 26)); }
    { auto a = inner (humArea); auto row = a.removeFromTop (28); dehumOn.button.setBounds (row.removeFromLeft (100)); row.removeFromLeft (8); humFreq.box.setBounds (row); a.removeFromTop (8); place (humHarm, a.removeFromTop (120).withSizeKeepingCentre (120, 120)); }
    {
        auto a = inner (noiseArea);
        auto row = a.removeFromTop (28); denoiseOn.button.setBounds (row.removeFromLeft (110)); row.removeFromLeft (8); noiseMode.box.setBounds (row.removeFromLeft (120)); row.removeFromLeft (8); learn.button.setBounds (row);
        a.removeFromTop (8);
        auto k = a.removeFromTop (120);
        place (reduction, k.removeFromLeft (k.getWidth() / 2)); place (noiseSens, k);
        a.removeFromTop (14); clearProfile.setBounds (a.removeFromTop (26).removeFromRight (140));
    }
    { auto a = inner (outArea); place (output, a.removeFromLeft (100).removeFromTop (120)); }
}

void AudioRepairEditor::timerCallback()
{
    spectrum.update();
    repaint (clipArea); repaint (clickArea); repaint (noiseArea); repaint (outArea);
}

void AudioRepairEditor::paint (Graphics& g)
{
    using namespace xazaui;
    g.fillAll (background);
    g.addTransform (content.getTransform());
    g.setColour (text); g.setFont (FontOptions (19.0f, Font::bold));
    g.drawText ("XAZA AUDIO REPAIR", 16, 8, 340, 24, Justification::centredLeft);
    g.setColour (green); g.setFont (FontOptions (10.0f));
    g.drawText ("XAZAINSPAIN AUDIO TECHNOLOGIES", 16, 30, 300, 14, Justification::centredLeft);
    g.setColour (panelEdge); g.drawHorizontalLine (56, 0.0f, (float) designW);
    const std::pair<Rectangle<int>, const char*> groups[] = { { clipArea, "CLIPPING" }, { clickArea, "CLICKS" }, { humArea, "HUM" }, { noiseArea, "NOISE" }, { outArea, "OUTPUT" } };
    const Colour gc[] = { clipColour, clickColour, humColour, noiseColour, dim };
    int i = 0;
    for (const auto& [a, name] : groups)
    {
        g.setColour (panel); g.fillRoundedRectangle (a.toFloat(), 4.0f);
        g.setColour (gc[i].withAlpha (0.6f)); g.drawRoundedRectangle (a.toFloat(), 4.0f, 1.0f);
        g.setColour (gc[i]); g.setFont (FontOptions (11.0f, Font::bold));
        g.drawText (name, a.reduced (10, 6).removeFromTop (14), Justification::centredLeft);
        ++i;
    }
    g.setFont (FontOptions (12.0f));
    g.setColour (text);
    g.drawText ("Runs redrawn: " + String (proc.clipsFixed()), clipArea.reduced (10, 10).removeFromBottom (40), Justification::centredLeft);
    g.drawText ("Clicks repaired: " + String (proc.clicksFixed()), clickArea.reduced (10, 10).removeFromBottom (58).removeFromTop (20), Justification::centredLeft);
    {
        const bool learning = proc.state.getRawParameterValue ("learn")->load() > 0.5f;
        const bool adaptive = proc.state.getRawParameterValue ("noiseMode")->load() > 0.5f;
        const String st = learning ? "Learning noise profile..." : adaptive ? "Adaptive noise estimate" : proc.hasProfile() ? "Noise profile stored" : "No profile: play noise only and press LEARN";
        g.setColour (learning ? red : (adaptive || proc.hasProfile()) ? green : warn);
        g.drawText (st, noiseArea.reduced (10, 10).removeFromBottom (26).withTrimmedRight (150), Justification::centredLeft);
    }
    auto s = outArea.reduced (10, 8); s.removeFromTop (22); s.removeFromLeft (104);
    auto line = [&] (const String& txt, Colour c) { g.setColour (c); g.drawText (txt, s.removeFromTop (20), Justification::centredLeft); };
    line ("Latency", dim);
    line (String (proc.getLatencySamples()) + " smp", text);
    line (String (1000.0 * proc.getLatencySamples() / jmax (1.0, proc.engineView().sampleRate()), 1) + " ms", text);
    s.removeFromTop (10);
    line ("Input peak", dim);
    line (String (proc.inputPeakDb(), 1) + " dBFS", proc.inputPeakDb() > -0.5f ? warn : text);
}
