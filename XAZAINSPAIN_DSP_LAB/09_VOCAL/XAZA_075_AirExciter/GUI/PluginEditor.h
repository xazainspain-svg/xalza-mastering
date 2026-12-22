// XAZA AIR EXCITER - editor. Its face is described in Identity.h and drawn by the shared XAZA skin kit.
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "Visualizer.h"
#include "Assistant.h"


/** Boost curve: applied now (green) and the set curve before back-off (dashed), 20 Hz .. 20 kHz, -3 .. +15 dB. */
class ToneDisplay : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit ToneDisplay (AirExciterProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
private:
    AirExciterProcessor& proc;
};

/** Band level (detector, HP 4 kHz) against the sensitivity, with the resulting back-off. */
class LevelMeter : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit LevelMeter (AirExciterProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
private:
    AirExciterProcessor& proc;
};

class AirExciterEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit AirExciterEditor (AirExciterProcessor&);
    ~AirExciterEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    struct Knob { juce::Slider s { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow }; juce::String name; std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att; };
    AirExciterProcessor& proc;
    xazaui::LookAndFeel lnf;
    juce::TooltipWindow tooltips { this, 600 };
    juce::Component content;
    xazaui::Visualizer<AirExciterProcessor, xazaui::Scene> visual { proc, xazaui::stage };
    xazaui::AssistBar<AirExciterProcessor, xazaui::Assistant> assist { proc };
    ToneDisplay display;
    LevelMeter meter;
    juce::ComboBox preset;
    std::array<Knob, 9> knobs;   // midair, midfreq, highair, highfreq, sensitivity, smooth, harmonics, mix, output
    juce::Rectangle<int> dispBox, meterBox, toneBox, adaptBox, outBox;
    float inPk = -120, outPk = -120;

    static constexpr int designW = 1000, designH = 600;
    static constexpr int fullW = designW + xazaui::stage.addW(), fullH = designH + xazaui::stage.addH() + xazaui::AssistBar<AirExciterProcessor, xazaui::Assistant>::height;   // with the room of the live scene and the assistant
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AirExciterEditor)
};
