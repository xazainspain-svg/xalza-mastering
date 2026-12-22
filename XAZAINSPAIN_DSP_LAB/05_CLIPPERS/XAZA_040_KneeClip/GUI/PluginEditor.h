// XAZA KNEE CLIP - editor. Its face is described in Identity.h and drawn by the shared XAZA skin kit.
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "Visualizer.h"
#include "Assistant.h"
#include <array>



/** Clip curve (input gain applied) and harmonics of a 0 dBFS sine. */
class CurveView : public juce::Component
{
public:
    explicit CurveView (KneeClipProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;

private:
    KneeClipProcessor& proc;
};

class KneeClipEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit KneeClipEditor (KneeClipProcessor&);
    ~KneeClipEditor() override;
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

    KneeClipProcessor& proc;
    xazaui::LookAndFeel lnf;
    juce::TooltipWindow tooltips { this, 600 };
    juce::Component content;
    xazaui::Visualizer<KneeClipProcessor, xazaui::Scene> visual { proc, xazaui::stage };
    xazaui::AssistBar<KneeClipProcessor, xazaui::Assistant> assist { proc };
    CurveView curve { proc };
    Knob input, ceiling, knee, asym, colour, mix, output;
    juce::ComboBox guard;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> guardAtt;
    juce::ComboBox presets;
    juce::Rectangle<int> harmArea, shapeArea, sideArea;
    float colPk = -120.0f;
    float inPeak = -120.0f, outPk = -120.0f;

    static constexpr int designW = 960, designH = 540;
    static constexpr int fullW = designW + xazaui::stage.addW(), fullH = designH + xazaui::stage.addH() + xazaui::AssistBar<KneeClipProcessor, xazaui::Assistant>::height;   // with the room of the live scene and the assistant
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KneeClipEditor)
};
