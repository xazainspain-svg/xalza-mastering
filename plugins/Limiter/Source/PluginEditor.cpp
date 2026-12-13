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
      unityAttachment (p.state, "unity", unityButton)
{
    setLookAndFeel (&lnf);
    deck.engine.setSources ({ &p.inputTap, &p.outputTap, [this]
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
    } });
    deck.onFullScreenChanged = [this] (bool) { resized(); repaint(); };

    for (auto* c : std::initializer_list<juce::Component*> { &deck, &input, &ceiling, &release, &clip, &autoRelease,
                                                              &link, &deltaButton, &unityButton, &inBar, &outBar, &grBar })
        addAndMakeVisible (c);
    addAndMakeVisible (licenseBanner);
    licenseBanner.onLayoutChange = [this] { resized(); };
    setSize (1280, 840);
    startTimerHz (30);
}

LimiterEditor::~LimiterEditor()
{
    setLookAndFeel (nullptr);
}

void LimiterEditor::paint (juce::Graphics& g)
{
    if (deck.isFullScreen())
    {
        g.fillAll (xalza::colours::crtBlack);
        return;
    }
    xalza::drawChassis (g, getLocalBounds(), "Limit", "True-peak limiter  /  Mastering Engine MX-2026");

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
    if (deck.isFullScreen())
    {
        for (auto* c : getChildren())
            c->setVisible (c == &deck);
        deck.setBounds (getLocalBounds());
        return;
    }
    for (auto* c : getChildren())
        c->setVisible (true);
    licenseBanner.setVisible (licenseBanner.preferredHeight() > 0);
    licenseBanner.setBounds ((getWidth() - 340) / 2, 13, 340, 22);   // header centre, clear of title and subtitle

    auto area = getLocalBounds().reduced (28, 8).withTrimmedTop (48).withTrimmedBottom (14);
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
    deltaButton.setBounds (buttons.removeFromTop (buttons.getHeight() / 2).reduced (8, 18));
    unityButton.setBounds (buttons.reduced (8, 18));
    const auto kw = lp.getWidth() / 6;
    for (auto* k : { &input, &ceiling, &release, &clip, &autoRelease, &link })
        k->setBounds (lp.removeFromLeft (kw).reduced (6, 0));
}

void LimiterEditor::timerCallback()
{
    const auto gr = juce::Decibels::gainToDecibels (processor.limiter.popMinGain(), -60.0f);
    grHold = juce::jmin (gr, grHold * 0.85f);
    grBar.setValue (grHold);
    outBar.setValue (processor.outputMeter.getCurrentDb());
    inBar.setValue (deck.engine.isActive() ? processor.outputMeter.getCurrentDb() - grHold : -100.0f);
    if (! deck.isFullScreen())
        repaint (meterColumn);
}
