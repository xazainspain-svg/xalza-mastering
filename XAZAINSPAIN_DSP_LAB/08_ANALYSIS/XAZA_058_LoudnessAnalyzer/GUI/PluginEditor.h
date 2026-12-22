// XAZA LOUDNESS ANALYZER - editor. Its face is described in Identity.h and drawn by the shared XAZA skin kit.
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "Visualizer.h"
#include "Assistant.h"


class LoudnessAnalyzerEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit LoudnessAnalyzerEditor (LoudnessAnalyzerProcessor&);
    ~LoudnessAnalyzerEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    LoudnessAnalyzerProcessor& proc;
    xazaui::LookAndFeel lnf;
    juce::TooltipWindow tooltips { this, 600 };
    juce::Component content;
    xazaui::Visualizer<LoudnessAnalyzerProcessor, xazaui::Scene> visual { proc, xazaui::stage };
    xazaui::AssistBar<LoudnessAnalyzerProcessor, xazaui::Assistant> assist { proc };
    juce::ComboBox target;
    juce::Slider customLufs { juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight },
                 customTp { juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight };
    juce::TextButton reset { "RESET" };
    juce::ToggleButton pause { "PAUSE" }, resetOnPlay { "RESET ON PLAY" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> targetAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> lufsAtt, tpAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> pauseAtt, playAtt;
    juce::Rectangle<int> mainArea, targetArea, meterArea, historyArea;
    std::vector<float> histM, histS;
    float tpShortHold = -200.0f;

    static constexpr int designW = 980, designH = 580;
    static constexpr int fullW = designW + xazaui::stage.addW(), fullH = designH + xazaui::stage.addH() + xazaui::AssistBar<LoudnessAnalyzerProcessor, xazaui::Assistant>::height;   // with the room of the live scene and the assistant
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LoudnessAnalyzerEditor)
};
