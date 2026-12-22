// XAZA STEP EQ - editor. Its face is described in Identity.h and drawn by the shared XAZA skin kit.
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "XazaSkin.h"



/** Curve of set A (green) and set B (amber, when not Linked). */
class CurveView : public juce::Component
{
public:
    explicit CurveView (StepEqProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
private:
    StepEqProcessor& proc;
};

class StepEqEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit StepEqEditor (StepEqProcessor&);
    ~StepEqEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void selectSet (int set);
    void copySet();

    struct Knob
    {
        juce::Slider slider { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow };
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };

    StepEqProcessor& proc;
    xazaui::LookAndFeel lnf;
    juce::TooltipWindow tooltips { this, 600 };
    juce::Component content;   // laid out at the design size, scaled as a whole
    CurveView curve { proc };
    std::vector<std::unique_ptr<Knob>> knobs;   // StepEqProcessor::setControls() order
    Knob output;
    juce::ComboBox channels, qlaw, presets;
    juce::TextButton setA { "A" }, setB { "B" }, copy { "COPY A > B" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> channelsAtt, qlawAtt;
    juce::Rectangle<int> knobArea;
    float inPeak = -120.0f, outPk = -120.0f;
    int selected = 0;

    static constexpr int designW = 960, designH = 520;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StepEqEditor)
};
