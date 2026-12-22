// XAZA LOUDNESS ANALYZER - editor. XAZAINSPAIN visual identity: graphite, matte surfaces, technological green.
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"

namespace xazaui
{
    const juce::Colour background { 0xff1b1e21 }, panel { 0xff24282c }, panelEdge { 0xff31363b },
                       text { 0xffd9dee2 }, dim { 0xff8a939b }, green { 0xff2fd67b }, greenDim { 0xff1d7a49 }, warn { 0xffe0b341 }, red { 0xffe0564b };

    class LookAndFeel : public juce::LookAndFeel_V4
    {
    public:
        LookAndFeel();
        void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override;
        void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
        void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    };
}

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
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LoudnessAnalyzerEditor)
};
