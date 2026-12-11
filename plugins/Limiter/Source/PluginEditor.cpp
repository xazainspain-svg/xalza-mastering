#include "PluginEditor.h"

LimiterEditor::LimiterEditor (LimiterProcessor& p)
    : AudioProcessorEditor (p), processor (p),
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
    for (auto* c : std::initializer_list<juce::Component*> { &input, &ceiling, &release, &clip, &autoRelease,
                                                              &link, &deltaButton, &unityButton, &grBar, &outBar })
        addAndMakeVisible (c);
    setSize (620, 420);
    startTimerHz (30);
}

LimiterEditor::~LimiterEditor()
{
    setLookAndFeel (nullptr);
}

void LimiterEditor::paint (juce::Graphics& g)
{
    auto area = xalza::drawHeader (g, getLocalBounds(), "Limiter", &lnf);
    auto meters = area.removeFromRight (140).reduced (10);
    auto labels = meters.removeFromBottom (36);

    g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
    auto left = labels.removeFromLeft (labels.getWidth() / 2);
    g.setColour (xalza::colours::textDim);
    g.drawText ("GR", left.removeFromTop (16), juce::Justification::centred);
    g.drawText ("OUT TP", labels.removeFromTop (16), juce::Justification::centred);
    g.setColour (xalza::colours::text);
    g.drawText (grText, left, juce::Justification::centred);
    g.drawText (tpText, labels, juce::Justification::centred);
}

void LimiterEditor::resized()
{
    auto area = getLocalBounds().withTrimmedTop (40);
    auto meters = area.removeFromRight (140).reduced (10);
    meters.removeFromBottom (36);
    grBar.setBounds (meters.removeFromLeft (meters.getWidth() / 2).reduced (12, 4));
    outBar.setBounds (meters.reduced (12, 4));

    area = area.reduced (10);
    auto buttons = area.removeFromBottom (30);
    deltaButton.setBounds (buttons.removeFromLeft (buttons.getWidth() / 2).reduced (20, 0));
    unityButton.setBounds (buttons.reduced (20, 0));

    const auto w = area.getWidth() / 3;
    auto top = area.removeFromTop (area.getHeight() / 2);
    input.setBounds (top.removeFromLeft (w));
    ceiling.setBounds (top.removeFromLeft (w));
    release.setBounds (top);
    clip.setBounds (area.removeFromLeft (w));
    autoRelease.setBounds (area.removeFromLeft (w));
    link.setBounds (area);
}

void LimiterEditor::timerCallback()
{
    const auto gr = juce::Decibels::gainToDecibels (processor.limiter.popMinGain(), -60.0f);
    grHold = juce::jmin (gr, grHold * 0.85f);   // instant attack, smooth fall back to 0
    grBar.setValue (grHold);
    outBar.setValue (processor.outputMeter.getCurrentDb());

    const auto newGr = juce::String (grHold, 1);
    const auto newTp = juce::String (processor.outputMeter.getMaxDb(), 1);
    if (newGr != grText || newTp != tpText)
    {
        grText = newGr;
        tpText = newTp;
        repaint();
    }
}
