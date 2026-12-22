// XAZA PRECISION CLIP - editor. Its face is described in Identity.h and drawn by the shared XAZA skin kit.
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "Visualizer.h"
#include "Assistant.h"


class PrecisionClipEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit PrecisionClipEditor (PrecisionClipProcessor&);
    ~PrecisionClipEditor() override;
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

    void setupKnob (Knob&, const char* id, const char* name);
    void setupToggle (Toggle&, const char* id, const char* name);
    void setupChoice (Choice&, const char* id);

    PrecisionClipProcessor& proc;
    xazaui::LookAndFeel lnf;
    juce::Component content;   // laid out at the design size, scaled as a whole
    xazaui::Visualizer<PrecisionClipProcessor, xazaui::Scene> visual { proc, xazaui::stage };
    xazaui::AssistBar<PrecisionClipProcessor, xazaui::Assistant> assist { proc };
    Knob input, ceiling, knee, asym, output, mix;
    Toggle adaa, delta, match, guard;
    Choice curve, os, stereo;
    juce::ComboBox presets;
    juce::Rectangle<int> curveArea, historyArea, meterArea;
    float inPeak = -120.0f, outTp = -120.0f, depth = 0.0f, clipPct = 0.0f, guardDb = 0.0f;
    std::array<float, PrecisionClipProcessor::historySize> hist {};

    static constexpr int designW = 900, designH = 470;
    static constexpr int fullW = designW + xazaui::stage.addW(), fullH = designH + xazaui::stage.addH() + xazaui::AssistBar<PrecisionClipProcessor, xazaui::Assistant>::height;   // with the room of the live scene and the assistant
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PrecisionClipEditor)
};
