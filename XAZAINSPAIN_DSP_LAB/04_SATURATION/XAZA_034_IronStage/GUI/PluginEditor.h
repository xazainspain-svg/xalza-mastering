// XAZA IRON STAGE - editor. Its face is described in Identity.h and drawn by the shared XAZA skin kit.
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "Visualizer.h"
#include "Assistant.h"
#include <array>



/** Saturation curve of the core and harmonics of a test sine. */
class CurveView : public juce::Component
{
public:
    explicit CurveView (IronStageProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;

private:
    IronStageProcessor& proc;
};

class IronStageEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit IronStageEditor (IronStageProcessor&);
    ~IronStageEditor() override;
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

    IronStageProcessor& proc;
    xazaui::LookAndFeel lnf;
    juce::TooltipWindow tooltips { this, 600 };
    juce::Component content;
    xazaui::Visualizer<IronStageProcessor, xazaui::Scene> visual { proc, xazaui::stage };
    xazaui::AssistBar<IronStageProcessor, xazaui::Assistant> assist { proc };
    CurveView curve { proc };
    Knob input, mix, output;
    juce::ComboBox core, band;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> coreAtt, bandAtt;
    juce::ComboBox presets;
    juce::Rectangle<int> harmArea, shapeArea, sideArea;
    float colPk = -120.0f;
    float inPeak = -120.0f, outPk = -120.0f;

    static constexpr int designW = 960, designH = 540;
    static constexpr int fullW = designW + xazaui::stage.addW(), fullH = designH + xazaui::stage.addH() + xazaui::AssistBar<IronStageProcessor, xazaui::Assistant>::height;   // with the room of the live scene and the assistant
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (IronStageEditor)
};
