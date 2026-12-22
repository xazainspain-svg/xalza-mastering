// XAZA DUAL STAGE COMP - editor. Its face is described in Identity.h and drawn by the shared XAZA skin kit.
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "Visualizer.h"
#include "Assistant.h"


class DualStageCompEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit DualStageCompEditor (DualStageCompProcessor&);
    ~DualStageCompEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;

    struct Knob
    {
        juce::Slider slider { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow };
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };
    struct Toggle
    {
        juce::ToggleButton button;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> attachment;
    };
    struct Choice
    {
        juce::ComboBox box;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> attachment;
    };

    void setupKnob (Knob&, const char* id, const char* name, const char* tip);
    void setupToggle (Toggle&, const char* id, const char* name, const char* tip);
    void setupChoice (Choice&, const char* id, const char* tip);

    DualStageCompProcessor& proc;
    xazaui::LookAndFeel lnf;
    juce::TooltipWindow tooltips { this, 600 };
    juce::Component content;   // laid out at the design size, scaled as a whole
    xazaui::Visualizer<DualStageCompProcessor, xazaui::Scene> visual { proc, xazaui::stage };
    xazaui::AssistBar<DualStageCompProcessor, xazaui::Assistant> assist { proc };
    Knob s1Thr, s2Thr, s2Ratio, s2Att, s2Rel, output, mix;
    Toggle s1On, s2On;
    Choice colour, stereo;
    float gr1 = 0.0f, gr2 = 0.0f;
    float needle = 0.0f;   // displayed gain reduction of the needle meter (300 ms integration)
    juce::ComboBox presets;
    juce::Rectangle<int> curveArea, historyArea, meterArea;
    float inPeak = -120.0f, outPk = -120.0f, gr = 0.0f, detDb = -120.0f, grHold = 0.0f;
    int grHoldFrames = 0;
    struct Point3 { float in, out, gr; };
    std::array<Point3, DualStageCompProcessor::historySize> hist {};

    static constexpr int designW = 960, designH = 520;
    static constexpr int fullW = designW + xazaui::stage.addW(), fullH = designH + xazaui::stage.addH() + xazaui::AssistBar<DualStageCompProcessor, xazaui::Assistant>::height;   // with the room of the live scene and the assistant
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DualStageCompEditor)
};
