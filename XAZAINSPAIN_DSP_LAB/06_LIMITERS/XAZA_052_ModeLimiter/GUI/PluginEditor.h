// XAZA MODE LIMITER - editor. Its face is described in Identity.h and drawn by the shared XAZA skin kit.
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "Visualizer.h"
#include "Assistant.h"
#include <array>



/** Gain reduction and output peak (bars) and short-term loudness history. */
class CurveView : public juce::Component
{
public:
    explicit CurveView (ModeLimiterProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    /** One history point per editor tick (30 Hz): gain reduction (dB) and short-term loudness (LUFS). */
    void push (float gr1, float gr2) { h1[(size_t) pos] = gr1; h2[(size_t) pos] = gr2; pos = (pos + 1) % histLen; }

private:
    static constexpr int histLen = 300;   // 10 s
    std::array<float, histLen> h1 {}, h2 {};
    int pos = 0;
    ModeLimiterProcessor& proc;
};

class ModeLimiterEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit ModeLimiterEditor (ModeLimiterProcessor&);
    ~ModeLimiterEditor() override;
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
    void setupKnob (Knob&, const char* name, const char* tip, const juce::String& paramId, juce::Colour c);

    ModeLimiterProcessor& proc;
    xazaui::LookAndFeel lnf;
    juce::TooltipWindow tooltips { this, 600 };
    juce::Component content;
    xazaui::Visualizer<ModeLimiterProcessor, xazaui::Scene> visual { proc, xazaui::stage };
    xazaui::AssistBar<ModeLimiterProcessor, xazaui::Assistant> assist { proc };
    CurveView curve { proc };
    Knob input, release, ceiling, link;
    juce::ComboBox mode;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> modeAtt;
    juce::Label modeLabel;
    juce::ToggleButton isp { "ISP DETECTION" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> ispAtt;
    juce::ToggleButton delta { "DELTA" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> deltaAtt;
    juce::ComboBox presets;
    juce::Rectangle<int> harmArea, shapeArea, sideArea;
    float inPeak = -120.0f, outPk = -120.0f;

    static constexpr int designW = 1120, designH = 580;
    static constexpr int fullW = designW + xazaui::stage.addW(), fullH = designH + xazaui::stage.addH() + xazaui::AssistBar<ModeLimiterProcessor, xazaui::Assistant>::height;   // with the room of the live scene and the assistant
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ModeLimiterEditor)
};
