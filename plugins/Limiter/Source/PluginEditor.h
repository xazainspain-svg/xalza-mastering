#pragma once
#include "PluginProcessor.h"

/** XAZA LIMIT: visual deck on the left, level / loudness column on the right,
    the limiter section along the bottom. */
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
    xalza::VisualDeck deck;
    xalza::Knob input, ceiling, release, clip, autoRelease, link;
    xalza::HardButton deltaButton { "Delta", true }, unityButton { "Unity gain", true }, latencyButton { "Low latency", true };
    juce::AudioProcessorValueTreeState::ButtonAttachment deltaAttachment, unityAttachment, latencyAttachment;
    xalza::LevelBar inBar { -60.0f, 0.0f }, outBar { -60.0f, 0.0f }, grBar { -24.0f, 0.0f, true };
    float grHold = 0.0f, inPeak = -100.0f;
    juce::Rectangle<int> meterColumn, limiterPanel;

    xalza::EditorScaler scaler;
    xalza::GpuRenderer gpu;   // last: detached first

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LimiterEditor)
};
