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

void VoiceView::paint (Graphics& g)
{
    using namespace xazaui;
    const auto all = getLocalBounds().toFloat();
    g.setColour (panel); g.fillRoundedRectangle (all, 4.0f);
    g.setColour (panelEdge); g.drawRoundedRectangle (all, 4.0f, 1.0f);
    g.setColour (dim); g.setFont (FontOptions (11.0f, Font::bold));
    g.drawText ("VOICES - pitch (cents) and delay of each voice, stereo position", all.reduced (12.0f, 8.0f).removeFromTop (16).toNearestInt(), Justification::centredLeft);
    const auto p = all.reduced (12.0f, 8.0f).withTrimmedTop (22.0f).withTrimmedLeft (40.0f).withTrimmedBottom (14.0f);
    g.setColour (background); g.fillRect (p);
    const auto s = proc.settings();
    // x: pan (L .. R) scaled by width; y: cents -36 .. +36
    auto xOf = [&] (float pan) { return p.getCentreX() + pan * 0.42f * p.getWidth(); };
    auto yOf = [&] (double c) { return p.getCentreY() - (float) (c / 36.0) * 0.5f * p.getHeight(); };
    g.setFont (FontOptions (10.0f));
    for (int c = -30; c <= 30; c += 10)
    {
        g.setColour (c == 0 ? panelEdge.brighter (0.3f) : panelEdge); g.drawHorizontalLine ((int) yOf (c), p.getX(), p.getRight());
        g.setColour (dim); g.drawText ((c > 0 ? "+" : "") + String (c), (int) p.getX() - 38, (int) yOf (c) - 7, 34, 14, Justification::centredRight);
    }
    g.setColour (panelEdge); g.drawVerticalLine ((int) xOf (0), p.getY(), p.getBottom());
    g.setColour (dim);
    g.drawText ("L", (int) xOf (-1) - 10, (int) p.getBottom() - 16, 20, 14, Justification::centred);
    g.drawText ("R", (int) xOf (1) - 10, (int) p.getBottom() - 16, 20, 14, Justification::centred);
    g.setColour (text); g.fillEllipse (xOf (0) - 6, yOf (0) - 6, 12, 12);   // dry
    const float w = s.width, c = s.detuneCents;
    const double d = 10.0 + s.delayMs;
    auto voice = [&] (float pan, double cents, double ms, Colour col, float lo = 1.0f, float hi = 1.0f)
    {
        const float x = xOf (pan * w);
        if (lo != hi) { g.setColour (col.withAlpha (0.25f)); const float y1 = yOf (cents * hi), y2 = yOf (cents * lo); g.fillRoundedRectangle (x - 10, jmin (y1, y2), 20, std::abs (y2 - y1), 4); }
        g.setColour (col); g.fillEllipse (x - 8, yOf (cents) - 8, 16, 16);
        g.setColour (dim); g.drawText (String (cents, 1) + " c  " + String (ms, 1) + " ms", (int) x - 60, (int) yOf (cents) + 10, 120, 14, Justification::centred);
    };
    const bool drift = s.style == xaza::dtw::Style::Drift;
    voice (-1.0f, c, d, green, drift ? 0.4f : 1.0f, drift ? 1.6f : 1.0f);
    voice (1.0f, -c, d, erColour, drift ? 0.4f : 1.0f, drift ? 1.6f : 1.0f);
    if (s.style == xaza::dtw::Style::Spread)
    {
        voice (-0.6f, -0.5 * c, d + 7.3, green.withAlpha (0.7f));
        voice (0.6f, 0.5 * c, d + 7.3, erColour.withAlpha (0.7f));
    }
}

void FocusView::paint (Graphics& g)
{
    using namespace xazaui;
    const auto all = getLocalBounds().toFloat();
    g.setColour (panel); g.fillRoundedRectangle (all, 4.0f);
    g.setColour (panelEdge); g.drawRoundedRectangle (all, 4.0f, 1.0f);
    g.setColour (dim); g.setFont (FontOptions (11.0f, Font::bold));
    g.drawText ("FOCUS - level of the voices vs frequency (bass stays dry)", all.reduced (12.0f, 8.0f).removeFromTop (16).toNearestInt(), Justification::centredLeft);
    const auto p = all.reduced (12.0f, 8.0f).withTrimmedTop (22.0f).withTrimmedLeft (34.0f).withTrimmedBottom (14.0f);
    g.setColour (background); g.fillRect (p);
    const auto s = proc.settings();
    const double fs = proc.rate(), fmax = jmin (20000.0, 0.45 * fs), lmin = std::log (20.0), lmax = std::log (fmax);
    auto xOf = [&] (double hz) { return p.getX() + (float) ((std::log (hz) - lmin) / (lmax - lmin)) * p.getWidth(); };
    auto yOf = [&] (double db) { return p.getY() + (float) jlimit (0.0, 1.0, -db / 48.0) * p.getHeight(); };
    g.setFont (FontOptions (10.0f));
    for (double hz : { 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0, 20000.0 })
    {
        if (hz > fmax) continue;
        const float x = xOf (hz);
        g.setColour (panelEdge); g.drawVerticalLine ((int) x, p.getY(), p.getBottom());
        g.setColour (dim); g.drawText (hz >= 1000 ? String (hz / 1000, 0) + "k" : String ((int) hz), (int) x - 20, (int) p.getBottom(), 40, 14, Justification::centred);
    }
    for (double db = 0; db >= -48; db -= 12)
    {
        g.setColour (panelEdge); g.drawHorizontalLine ((int) yOf (db), p.getX(), p.getRight());
        g.setColour (dim); g.drawText (String ((int) db), (int) p.getX() - 32, (int) yOf (db) - 7, 28, 14, Justification::centredRight);
    }
    const auto k = xaza::dsp::designBiquad (xaza::dsp::FilterType::HighPass, fs, jmin ((double) s.focusHz, 0.45 * fs));
    Path path, fill; bool started = false;
    for (float x = p.getX(); x <= p.getRight(); x += 2.0f)
    {
        const double hz = std::exp (lmin + (x - p.getX()) / p.getWidth() * (lmax - lmin));
        const float y = yOf (s.focusHz > 20.5f ? k.magnitudeDb (hz, fs) : 0.0);
        if (! started) { path.startNewSubPath (x, y); fill.startNewSubPath (x, p.getBottom()); started = true; } else path.lineTo (x, y);
        fill.lineTo (x, y);
    }
    fill.lineTo (p.getRight(), p.getBottom()); fill.closeSubPath();
    g.setColour (green.withAlpha (0.14f)); g.fillPath (fill);
    g.setColour (green); g.strokePath (path, PathStrokeType (2.0f));
    g.setColour (text); g.setFont (FontOptions (13.0f, Font::bold));
    g.drawText ("Focus " + String ((int) s.focusHz) + " Hz", p.reduced (10, 6).removeFromTop (18).toNearestInt(), Justification::topRight);
}

DetuneWidenerEditor::DetuneWidenerEditor (DetuneWidenerProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);
    content.addAndMakeVisible (voiceView);
    content.addAndMakeVisible (focusView);
    setupChoice (style, "STYLE", "Fixed: one voice per side. Spread: two voices per side (full and half detune, later in time). Drift: detune moves slowly between 40 % and 160 %.", "style");
    setupKnob (detune, "DETUNE", "Pitch shift of the voices: left up, right down (cents).", "detune", xazaui::green);
    setupKnob (delay, "DELAY", "Extra delay of the voices (they always sit 10 ms after the dry signal).", "delay", erColour);
    setupKnob (focus, "FOCUS", "High-pass on the voices: below this the signal stays dry and mono.", "focus", loColour);
    setupKnob (width, "WIDTH", "Stereo spread of the voices (0 % = both in the centre).", "width", modColour);
    setupKnob (mix, "MIX", "Dry/voices balance. 0 % = input unchanged.", "mix", xazaui::green);
    setupKnob (output, "OUTPUT", "Output level.", "output", xazaui::dim);
    int id = 1;
    for (const auto& fp : DetuneWidenerProcessor::factoryPresets()) presets.addItem (fp.name, id++);
    presets.setTextWhenNothingSelected ("Factory presets");
    presets.onChange = [this] { proc.applyFactoryPreset (presets.getSelectedId() - 1); };
    content.addAndMakeVisible (presets);
    setResizable (true, true);
    setResizeLimits (designW * 6 / 10, designH * 6 / 10, designW * 2, designH * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) designW / designH);
    setSize (designW, designH);
    startTimerHz (20);
}

DetuneWidenerEditor::~DetuneWidenerEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void DetuneWidenerEditor::setupKnob (Knob& k, const char* name, const char* tip, const String& paramId, Colour c)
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

void DetuneWidenerEditor::setupChoice (Choice& c, const char* name, const char* tip, const String& paramId)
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

void DetuneWidenerEditor::resized()
{
    content.setBounds (0, 0, designW, designH);
    content.setTransform (AffineTransform::scale ((float) getWidth() / designW, (float) getHeight() / designH));
    auto header = Rectangle<int> (0, 0, designW, 56).reduced (16, 12);
    presets.setBounds (header.removeFromRight (200));
    header.removeFromRight (20);
    style.box.setBounds (header.removeFromRight (130)); style.label.setBounds (header.removeFromRight (56));
    auto body = Rectangle<int> (0, 56, designW, designH - 56).reduced (16, 10);
    auto bottom = body.removeFromBottom (220);
    body.removeFromBottom (8);
    voiceView.setBounds (body.removeFromLeft (body.getWidth() * 55 / 100));
    body.removeFromLeft (10);
    focusView.setBounds (body);
    voiceArea = bottom.removeFromLeft (520); bottom.removeFromLeft (10);
    imageArea = bottom.removeFromLeft (360); bottom.removeFromLeft (10);
    outArea = bottom;
    auto place = [] (Knob& k, Rectangle<int> r) { r = r.reduced (2, 0); k.label.setBounds (r.removeFromTop (14)); k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, juce::jmin (84, r.getWidth()), 18); k.slider.setBounds (r); };
    auto row = [&] (Rectangle<int> a, std::initializer_list<Knob*> ks)
    {
        a = a.reduced (8, 8); a.removeFromTop (24); a = a.removeFromTop (150);
        const int w = a.getWidth() / (int) ks.size();
        for (auto* k : ks) place (*k, a.removeFromLeft (w));
    };
    row (voiceArea, { &detune, &delay, &focus });
    row (imageArea, { &width, &mix });
    row (outArea, { &output });
}

void DetuneWidenerEditor::timerCallback()
{
    voiceView.repaint();
    focusView.repaint();
    repaint (outArea.transformedBy (content.getTransform()));
}

void DetuneWidenerEditor::paint (Graphics& g)
{
    using namespace xazaui;
    g.fillAll (background);
    g.addTransform (content.getTransform());
    g.setColour (text); g.setFont (FontOptions (19.0f, Font::bold));
    g.drawText ("XAZA DETUNE WIDENER", 16, 8, 340, 24, Justification::centredLeft);
    g.setColour (green); g.setFont (FontOptions (10.0f));
    g.drawText ("XAZAINSPAIN AUDIO TECHNOLOGIES", 16, 30, 300, 14, Justification::centredLeft);
    g.setColour (panelEdge); g.drawHorizontalLine (56, 0.0f, (float) designW);
    const std::pair<Rectangle<int>, const char*> groups[] = { { voiceArea, "VOICES" }, { imageArea, "IMAGE" }, { outArea, "OUTPUT" } };
    const Colour gc[] = { green, modColour, dim };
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
