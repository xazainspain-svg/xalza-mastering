// XAZA MULTIBAND IMAGER - editor. Its face is described in Identity.h and drawn by the shared XAZA skin kit.
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "Visualizer.h"
#include "Assistant.h"


/** Frequency strip split at the crossovers: per band the width (bar), widening (hatched) and measured correlation;
    vector scope of the output on the right. */
class ImageDisplay : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit ImageDisplay (MultibandImagerProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
private:
    MultibandImagerProcessor& proc;
};

class MultibandImagerEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit MultibandImagerEditor (MultibandImagerProcessor&);
    ~MultibandImagerEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    struct Knob { juce::Slider s { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow }; juce::String name; std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att; };
    MultibandImagerProcessor& proc;
    xazaui::LookAndFeel lnf;
    juce::TooltipWindow tooltips { this, 600 };
    juce::Component content;
    xazaui::Visualizer<MultibandImagerProcessor, xazaui::Scene> visual { proc, xazaui::stage };
    xazaui::AssistBar<MultibandImagerProcessor, xazaui::Assistant> assist { proc };
    ImageDisplay display;
    juce::ComboBox preset;
    std::array<Knob, 13> knobs;   // f1, f2, f3, w1, a1, w2, a2, w3, a3, w4, a4, size, output
    juce::Rectangle<int> dispBox, xoBox, bandBox, outBox;
    float inPk = -120, outPk = -120;

    static constexpr int designW = 1040, designH = 620;
    static constexpr int fullW = designW + xazaui::stage.addW(), fullH = designH + xazaui::stage.addH() + xazaui::AssistBar<MultibandImagerProcessor, xazaui::Assistant>::height;   // with the room of the live scene and the assistant
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MultibandImagerEditor)
};
