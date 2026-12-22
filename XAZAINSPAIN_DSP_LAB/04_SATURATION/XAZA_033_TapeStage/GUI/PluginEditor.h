// XAZA TAPE STAGE - editor. Its face is described in Identity.h and drawn by the shared XAZA skin kit.
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "Visualizer.h"
#include "Assistant.h"
#include <array>



/** Saturation curve, harmonics of a test sine, and the small-signal response of the machine. */
class CurveView : public juce::Component
{
public:
    explicit CurveView (TapeStageProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;

private:
    TapeStageProcessor& proc;
};

class TapeStageEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit TapeStageEditor (TapeStageProcessor&);
    ~TapeStageEditor() override;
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

    TapeStageProcessor& proc;
    xazaui::LookAndFeel lnf;
    juce::TooltipWindow tooltips { this, 600 };
    juce::Component content;
    xazaui::Visualizer<TapeStageProcessor, xazaui::Scene> visual { proc, xazaui::stage };
    xazaui::AssistBar<TapeStageProcessor, xazaui::Assistant> assist { proc };
    CurveView curve { proc };
    Knob input, mix, output;
    juce::ComboBox speed, bias;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> speedAtt, biasAtt;
    juce::ComboBox presets;
    juce::Rectangle<int> harmArea, shapeArea, sideArea;
    float colPk = -120.0f;
    float inPeak = -120.0f, outPk = -120.0f;

    static constexpr int designW = 960, designH = 540;
    static constexpr int fullW = designW + xazaui::stage.addW(), fullH = designH + xazaui::stage.addH() + xazaui::AssistBar<TapeStageProcessor, xazaui::Assistant>::height;   // with the room of the live scene and the assistant
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TapeStageEditor)
};
