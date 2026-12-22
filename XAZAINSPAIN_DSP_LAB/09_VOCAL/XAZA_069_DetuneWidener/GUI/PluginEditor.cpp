#include "PluginEditor.h"

using namespace juce;


namespace
{
const juce::Colour loColour (xazaui::serA), erColour (xazaui::serB), modColour (xazaui::serC);
}

using namespace juce;

void VoiceView::paint (Graphics& g)
{
    using namespace xazaui;
    XAZA_SCREEN;
    const auto all = getLocalBounds().toFloat();
    screenBox (g, all);
    g.setColour (dim); g.setFont (xazaui::uiFont (11.0f, Font::bold));
    g.drawText ("VOICES - pitch (cents) and delay of each voice, stereo position", all.reduced (12.0f, 8.0f).removeFromTop (16).toNearestInt(), Justification::centredLeft);
    const auto p = all.reduced (12.0f, 8.0f).withTrimmedTop (22.0f).withTrimmedLeft (40.0f).withTrimmedBottom (14.0f);
    xazaui::screenFill (g, p);
    const auto s = proc.settings();
    // x: pan (L .. R) scaled by width; y: cents -36 .. +36
    auto xOf = [&] (float pan) { return p.getCentreX() + pan * 0.42f * p.getWidth(); };
    auto yOf = [&] (double c) { return p.getCentreY() - (float) (c / 36.0) * 0.5f * p.getHeight(); };
    g.setFont (xazaui::uiFont (10.0f));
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
    XAZA_SCREEN;
    const auto all = getLocalBounds().toFloat();
    screenBox (g, all);
    g.setColour (dim); g.setFont (xazaui::uiFont (11.0f, Font::bold));
    g.drawText ("FOCUS - level of the voices vs frequency (bass stays dry)", all.reduced (12.0f, 8.0f).removeFromTop (16).toNearestInt(), Justification::centredLeft);
    const auto p = all.reduced (12.0f, 8.0f).withTrimmedTop (22.0f).withTrimmedLeft (34.0f).withTrimmedBottom (14.0f);
    xazaui::screenFill (g, p);
    const auto s = proc.settings();
    const double fs = proc.rate(), fmax = jmin (20000.0, 0.45 * fs), lmin = std::log (20.0), lmax = std::log (fmax);
    auto xOf = [&] (double hz) { return p.getX() + (float) ((std::log (hz) - lmin) / (lmax - lmin)) * p.getWidth(); };
    auto yOf = [&] (double db) { return p.getY() + (float) jlimit (0.0, 1.0, -db / 48.0) * p.getHeight(); };
    g.setFont (xazaui::uiFont (10.0f));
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
    xazaui::strokeTrace (g, path, green, 2.0f);
    g.setColour (text); g.setFont (xazaui::uiFont (13.0f, Font::bold));
    g.drawText ("Focus " + String ((int) s.focusHz) + " Hz", p.reduced (10, 6).removeFromTop (18).toNearestInt(), Justification::topRight);
}

DetuneWidenerEditor::DetuneWidenerEditor (DetuneWidenerProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);
    content.addAndMakeVisible (visual);
    content.addAndMakeVisible (assist);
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
    content.sendLookAndFeelChange();   // value boxes are created before the skin is known
    setResizable (true, true);
    setResizeLimits (fullW * 6 / 10, fullH * 6 / 10, fullW * 2, fullH * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) fullW / fullH);
    setSize (fullW, fullH);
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
    k.label.setFont (xazaui::uiFont (11.0f, Font::bold));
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
    c.label.setFont (xazaui::uiFont (11.0f, Font::bold));
    c.label.setJustificationType (Justification::centredLeft);
    content.addAndMakeVisible (c.box);
    content.addAndMakeVisible (c.label);
}

void DetuneWidenerEditor::resized()
{
    content.setBounds (0, 0, fullW, fullH);
    assist.setBounds ({});   // not part of the arrangement
    content.setTransform (AffineTransform::scale ((float) getWidth() / fullW, (float) getHeight() / fullH));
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
    visual.place (content, Rectangle<int> (0, 56, designW, designH - 56).reduced (16, 10), { &voiceArea, &imageArea, &outArea });
    assist.place (16, fullH - assist.height, fullW - 32);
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
    g.addTransform (content.getTransform());
    lnf.paintFace (g, content, fullW, fullH);
    const std::pair<Rectangle<int>, const char*> groups[] = { { voiceArea, "VOICES" }, { imageArea, "IMAGE" }, { outArea, "OUTPUT" } };
    int i = 0;
    for (const auto& [a, name] : groups)
    {
        panelBox (g, a, name, i);
        ++i;
    }
    g.setColour (dim); g.setFont (xazaui::uiFont (11.0f));
    g.drawText ("Latency 0  |  out " + String (proc.wetLevelDb(), 1) + " dBFS", outArea.reduced (10, 8).removeFromBottom (16), Justification::centredLeft);
}
