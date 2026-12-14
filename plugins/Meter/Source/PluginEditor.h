#pragma once
#include "PluginProcessor.h"

/** XAZA SCOPE: the visual engine as the main instrument, with a loudness column. */
class MeterEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit MeterEditor (MeterProcessor&);
    ~MeterEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;

    MeterProcessor& processor;
    xalza::XalzaLookAndFeel lnf;
    xalza::VisualDeck deck;
    xalza::HardButton resetButton { "Reset" };
    juce::ComboBox targetBox;
    xalza::LevelBar momentaryBar { -48.0f, 0.0f }, shortTermBar { -48.0f, 0.0f };
    juce::Rectangle<int> column;

    xalza::EditorScaler scaler;
    xalza::GpuRenderer gpu;   // last: detached first

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MeterEditor)
};
