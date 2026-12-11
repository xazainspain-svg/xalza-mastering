#pragma once
#include "PluginProcessor.h"

class MeterEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit MeterEditor (MeterProcessor&);
    ~MeterEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;

    struct Readout { juce::String name, unit; float value; };

    MeterProcessor& processor;
    xalza::XalzaLookAndFeel lnf;
    xalza::LevelBar momentaryBar { -48.0f, 0.0f }, shortTermBar { -48.0f, 0.0f };
    juce::TextButton resetButton { "RESET" };
    juce::ComboBox targetBox;
    std::array<Readout, 5> readouts;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MeterEditor)
};
