#include "PluginEditor.h"

LimiterEditor::LimiterEditor (LimiterProcessor& p)
    : AudioProcessorEditor (p), processor (p),
      deck (p.visualState()),
      input (p.state, "input", "Input"),
      ceiling (p.state, "ceiling", "Ceiling"),
      release (p.state, "release", "Release"),
      clip (p.state, "clip", "Clip"),
      autoRelease (p.state, "autoRelease", "Auto release"),
      link (p.state, "link", "Stereo link"),
      deltaAttachment (p.state, "delta", deltaButton),
      unityAttachment (p.state, "unity", unityButton),
      latencyAttachment (p.state, "latency", latencyButton)
{
    setLookAndFeel (&lnf);
    xalza::VisualSources src { &p.inputTap, &p.outputTap, [this]
    {
        xalza::MeterSnapshot m;
        m.lufsM = processor.outputLoudness.getMomentary();
        m.lufsS = processor.outputLoudness.getShortTerm();
        m.lufsI = processor.outputLoudness.getIntegrated();
        m.lra = processor.outputLoudness.getRange();
        m.truePeakDb = processor.outputMeter.getCurrentDb();
        m.truePeakMaxDb = processor.outputMeter.getMaxDb();
        m.ceilingDb = processor.state.getRawParameterValue ("ceiling")->load();
        m.gainReductionDb = grHold;
        m.hasGainReduction = true;
        return m;
    } };
    src.latencySamples = [&p] { return p.getLatencySamples(); };
    deck.engine.setSources (src);
    deck.onFullScreenChanged = [this] (bool) { resized(); repaint(); };

    for (auto* c : std::initializer_list<juce::Component*> { &deck, &input, &ceiling, &release, &clip, &autoRelease,
                                                              &link, &deltaButton, &unityButton, &latencyButton, &inBar, &outBar, &grBar })
        addAndMakeVisible (c);
    scaler.init (*this, 1280, 840, p.visualState());
    gpu.attachIfEnabled (*this);
    startTimerHz (30);
}

LimiterEditor::~LimiterEditor()
{
    gpu.detach();
    setLookAndFeel (nullptr);
}

void LimiterEditor::paint (juce::Graphics& g)
{
    if (deck.isFullScreen())
    {
        g.fillAll (xalza::colours::crtBlack);
        return;
    }
    scaler.apply (g);   // drawn at design size, scaled with the window
    xalza::drawChassis (g, scaler.bounds(), "TL1", "True-peak limiter  /  Mastering Engine MX-2026");

    // level column
    xalza::drawInsetPanel (g, meterColumn.toFloat());
    auto col = meterColumn.reduced (10);
    xalza::drawEngravedText (g, "Levels", col.removeFromTop (20).toFloat(), juce::Justification::centred, 12.0f, true);
    auto labels = col.removeFromTop (16);
    const auto w3 = labels.getWidth() / 3;
    for (auto* t : { "In", "Out", "GR" })
        xalza::drawEngravedText (g, t, labels.removeFromLeft (w3).toFloat(), juce::Justification::centred, 10.0f, true);

    // readouts (recessed green displays, as in the reference)
    auto readouts = meterColumn.reduced (10).removeFromBottom (210);
    auto box = [&] (const juce::String& caption, const juce::String& value)
    {
        auto r = readouts.removeFromTop (70);
        xalza::drawEngravedText (g, caption, r.removeFromTop (18).toFloat(), juce::Justification::centredLeft, 10.0f, true);
        auto d = r.reduced (0, 4).toFloat();
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.fillRoundedRectangle (d, 4.0f);
        g.setColour (xalza::colours::crtBlack);
        g.fillRoundedRectangle (d.reduced (2.0f), 3.0f);
        g.setColour (xalza::colours::phosphor);
        g.setFont (xalza::fonts::mono (22.0f));
        g.drawText (value, d.reduced (10.0f, 0.0f), juce::Justification::centredRight);
    };
    auto fmt = [] (float v, const char* unit) { return v <= -99.0f ? juce::String ("--") : juce::String (v, 1) + unit; };
    box ("LUFS (I)", fmt (processor.outputLoudness.getIntegrated(), ""));
    box ("True peak max", fmt (processor.outputMeter.getMaxDb(), " dBTP"));
    box ("Range", juce::String (processor.outputLoudness.getRange(), 1) + " LU");

    // limiter section
    xalza::drawInsetPanel (g, limiterPanel.toFloat());
    xalza::drawEngravedText (g, "Limiter", limiterPanel.toFloat().withHeight (24).translated (14, 4),
                             juce::Justification::centredLeft, 12.0f, true);
}

void LimiterEditor::resized()
{
    const auto full = scaler.begin (*this);
    if (deck.isFullScreen())
    {
        for (auto* c : getChildren())
            c->setVisible (c == &deck || xalza::EditorScaler::isResizer (c));
        deck.setBounds (full);
        scaler.end (*this);
        return;
    }
    for (auto* c : getChildren())
        c->setVisible (true);

    auto area = full.reduced (28, 8).withTrimmedTop (48).withTrimmedBottom (14);
    limiterPanel = area.removeFromBottom (170);
    area.removeFromBottom (8);
    meterColumn = area.removeFromRight (230);
    area.removeFromRight (8);
    deck.setBounds (area);

    auto col = meterColumn.reduced (10).withTrimmedTop (40).withTrimmedBottom (220);
    const auto w3 = col.getWidth() / 3;
    inBar.setBounds (col.removeFromLeft (w3).reduced (14, 0));
    outBar.setBounds (col.removeFromLeft (w3).reduced (14, 0));
    grBar.setBounds (col.reduced (14, 0));

    auto lp = limiterPanel.reduced (14, 10).withTrimmedTop (18);
    auto buttons = lp.removeFromRight (170);
    const auto bh = buttons.getHeight() / 3;
    deltaButton.setBounds (buttons.removeFromTop (bh).reduced (8, 10));
    unityButton.setBounds (buttons.removeFromTop (bh).reduced (8, 10));
    latencyButton.setBounds (buttons.reduced (8, 10));
    const auto kw = lp.getWidth() / 6;
    for (auto* k : { &input, &ceiling, &release, &clip, &autoRelease, &link })
        k->setBounds (lp.removeFromLeft (kw).reduced (6, 0));
    scaler.end (*this);
}

void LimiterEditor::timerCallback()
{
    const auto gr = juce::Decibels::gainToDecibels (processor.activeLimiter().popMinGain(), -60.0f);
    grHold = juce::jmin (gr, grHold * 0.85f);
    grBar.setValue (grHold);
    outBar.setValue (processor.outputMeter.getCurrentDb());
    inBar.setValue (deck.engine.isActive() ? processor.outputMeter.getCurrentDb() - grHold : -100.0f);
    if (! deck.isFullScreen())
        repaint (scaler.toWindow (meterColumn));
}
