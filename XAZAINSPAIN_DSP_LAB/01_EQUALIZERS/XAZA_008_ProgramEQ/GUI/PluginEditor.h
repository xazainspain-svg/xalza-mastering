// XAZA PROGRAM EQ - editor. Its face is described in Identity.h and drawn by the shared XAZA skin kit.
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "Visualizer.h"
#include "Assistant.h"



/** Response curve of the current settings (dim lines: each section alone). */
class CurveView : public juce::Component
{
public:
    explicit CurveView (ProgramEqProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    juce::Rectangle<float> plot() const { return getLocalBounds().toFloat().reduced (30.0f, 14.0f).withTrimmedBottom (6.0f); }
    float freqToX (double f) const;
    float dbToY (double db) const;
    static constexpr double fLo = 10.0, fHi = 30000.0, dbRange = 18.0;
private:
    ProgramEqProcessor& proc;
};

class ProgramEqEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit ProgramEqEditor (ProgramEqProcessor&);
    ~ProgramEqEditor() override;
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

    ProgramEqProcessor& proc;
    xazaui::LookAndFeel lnf;
    juce::TooltipWindow tooltips { this, 600 };
    juce::Component content;
    xazaui::Visualizer<ProgramEqProcessor, xazaui::Scene> visual { proc, xazaui::stage };
    xazaui::AssistBar<ProgramEqProcessor, xazaui::Assistant> assist { proc };
    CurveView curve { proc };
    Knob lowFreq, lowBoost, lowAtten, highFreq, bandwidth, highBoost, attenFreq, highAtten, output;
    juce::ComboBox presets;
    juce::Rectangle<int> lowArea, boostArea, attenArea, sideArea;
    float inPeak = -120.0f, outPk = -120.0f;

    static constexpr int designW = 960, designH = 540;
    static constexpr int fullW = designW + xazaui::stage.addW(), fullH = designH + xazaui::stage.addH() + xazaui::AssistBar<ProgramEqProcessor, xazaui::Assistant>::height;   // with the room of the live scene and the assistant
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ProgramEqEditor)
};
