// XAZA AIR EQ - editor. Its face is described in Identity.h and drawn by the shared XAZA skin kit.
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "Visualizer.h"
#include "Assistant.h"
#include <array>



/** Response curve of the current settings (dim lines: each section alone). */
class CurveView : public juce::Component
{
public:
    explicit CurveView (AirEqProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    juce::Rectangle<float> plot() const { return getLocalBounds().toFloat().reduced (30.0f, 14.0f).withTrimmedBottom (6.0f); }
    float freqToX (double f) const;
    float dbToY (double db) const;
    static constexpr double fLo = 5.0, fHi = 40000.0, dbRange = 18.0;
private:
    AirEqProcessor& proc;
};

class AirEqEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit AirEqEditor (AirEqProcessor&);
    ~AirEqEditor() override;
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

    AirEqProcessor& proc;
    xazaui::LookAndFeel lnf;
    juce::TooltipWindow tooltips { this, 600 };
    juce::Component content;
    xazaui::Visualizer<AirEqProcessor, xazaui::Scene> visual { proc, xazaui::stage };
    xazaui::AssistBar<AirEqProcessor, xazaui::Assistant> assist { proc };
    CurveView curve { proc };
    std::array<Knob, xaza::air::numBells> bands;
    Knob airFreq, air, output;
    juce::ComboBox presets;
    juce::Rectangle<int> bandArea, airArea, sideArea;
    float inPeak = -120.0f, outPk = -120.0f;

    static constexpr int designW = 960, designH = 540;
    static constexpr int fullW = designW + xazaui::stage.addW(), fullH = designH + xazaui::stage.addH() + xazaui::AssistBar<AirEqProcessor, xazaui::Assistant>::height;   // with the room of the live scene and the assistant
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AirEqEditor)
};
