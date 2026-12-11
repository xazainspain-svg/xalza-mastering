#pragma once
#include "PluginProcessor.h"

class LimiterEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit LimiterEditor (LimiterProcessor&);
    ~LimiterEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;

    LimiterProcessor& processor;
    xalza::XalzaLookAndFeel lnf;
    xalza::Knob input, ceiling, release, clip, autoRelease, link;
    juce::ToggleButton deltaButton { "Delta" }, unityButton { "Unity gain" };
    juce::AudioProcessorValueTreeState::ButtonAttachment deltaAttachment, unityAttachment;
    xalza::LevelBar grBar { -24.0f, 0.0f, true }, outBar { -48.0f, 0.0f };
    float grHold = 0.0f;
    juce::String grText = "0.0", tpText = "-inf";

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LimiterEditor)
};
