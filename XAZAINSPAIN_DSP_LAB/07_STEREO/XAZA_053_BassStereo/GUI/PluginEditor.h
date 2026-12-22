// XAZA BASS STEREO - editor. Its face is described in Identity.h and drawn by the shared XAZA skin kit.
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "Visualizer.h"
#include "Assistant.h"


/** Frequency strip 20 Hz .. 20 kHz split at the crossovers: per band the width setting (bar), the measured
    correlation (-1 .. +1 marker) and side/mid level. */
class BandDisplay : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit BandDisplay (BassStereoProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
private:
    BassStereoProcessor& proc;
};

class BassStereoEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit BassStereoEditor (BassStereoProcessor&);
    ~BassStereoEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    struct Knob { juce::Slider s { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow }; juce::String name; std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att; };
    BassStereoProcessor& proc;
    xazaui::LookAndFeel lnf;
    juce::TooltipWindow tooltips { this, 600 };
    juce::Component content;
    xazaui::Visualizer<BassStereoProcessor, xazaui::Scene> visual { proc, xazaui::stage };
    xazaui::AssistBar<BassStereoProcessor, xazaui::Assistant> assist { proc };
    BandDisplay display;
    juce::ComboBox preset, listen;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> listenAtt;
    std::array<Knob, 8> knobs;   // f1, f2, f3, w1, w2, w3, w4, output
    juce::Rectangle<int> dispBox, xoBox, widthBox, outBox;
    float inPk = -120, outPk = -120;

    static constexpr int designW = 1000, designH = 600;
    static constexpr int fullW = designW + xazaui::stage.addW(), fullH = designH + xazaui::stage.addH() + xazaui::AssistBar<BassStereoProcessor, xazaui::Assistant>::height;   // with the room of the live scene and the assistant
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BassStereoEditor)
};
