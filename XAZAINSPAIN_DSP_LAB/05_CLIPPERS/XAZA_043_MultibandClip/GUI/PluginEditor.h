// XAZA MULTIBAND CLIP - editor. Its face is described in Identity.h and drawn by the shared XAZA skin kit.
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "Visualizer.h"
#include "Assistant.h"
#include <array>



/** Band clip curves and the crossover split. */
class CurveView : public juce::Component
{
public:
    explicit CurveView (MultibandClipProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;

private:
    MultibandClipProcessor& proc;
};

class MultibandClipEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit MultibandClipEditor (MultibandClipProcessor&);
    ~MultibandClipEditor() override;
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

    MultibandClipProcessor& proc;
    xazaui::LookAndFeel lnf;
    juce::TooltipWindow tooltips { this, 600 };
    juce::Component content;
    xazaui::Visualizer<MultibandClipProcessor, xazaui::Scene> visual { proc, xazaui::stage };
    xazaui::AssistBar<MultibandClipProcessor, xazaui::Assistant> assist { proc };
    CurveView curve { proc };
    std::array<Knob, xaza::mbc::numBands> bandDrive, bandCeil;
    Knob knee, input, xoLow, xoHigh, output, finalCeiling;
    juce::ComboBox finalClip;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> finalAtt;
    juce::ComboBox presets;
    juce::Rectangle<int> harmArea, shapeArea, sideArea;
    float colPk = -120.0f;
    float inPeak = -120.0f, outPk = -120.0f;

    static constexpr int designW = 1120, designH = 580;
    static constexpr int fullW = designW + xazaui::stage.addW(), fullH = designH + xazaui::stage.addH() + xazaui::AssistBar<MultibandClipProcessor, xazaui::Assistant>::height;   // with the room of the live scene and the assistant
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MultibandClipEditor)
};
