// XAZA TRANSIENT SHAPER - editor. Its face is described in Identity.h and drawn by the shared XAZA skin kit.
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "Visualizer.h"
#include "Assistant.h"


/** Scrolling view: detector level (grey) and applied gain (green boost / amber cut), last 2 s. */
class GainHistory : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit GainHistory (xaza::transient::Engine& e) : engine (e) {}
    void paint (juce::Graphics&) override;
    void refresh();
    float rangeDb = 12.0f;
private:
    xaza::transient::Engine& engine;
    std::vector<float> gain, level;
};

class TransientShaperEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit TransientShaperEditor (TransientShaperProcessor&);
    ~TransientShaperEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    struct Knob { juce::Slider s { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow }; juce::String name; std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att; };
    TransientShaperProcessor& proc;
    xazaui::LookAndFeel lnf;
    juce::TooltipWindow tooltips { this, 600 };
    juce::Component content;
    xazaui::Visualizer<TransientShaperProcessor, xazaui::Scene> visual { proc, xazaui::stage };
    xazaui::AssistBar<TransientShaperProcessor, xazaui::Assistant> assist { proc };
    GainHistory history;
    juce::ComboBox preset;
    std::array<Knob, 9> knobs;   // attack, sustain, atktime, sustime, range, focus, link, mix, output
    juce::ToggleButton delta { "DELTA" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> deltaAtt;
    juce::Rectangle<int> mainBox, timeBox, outBox, histBox;
    float inPk = -120, outPk = -120;

    static constexpr int designW = 940, designH = 560;
    static constexpr int fullW = designW + xazaui::stage.addW(), fullH = designH + xazaui::stage.addH() + xazaui::AssistBar<TransientShaperProcessor, xazaui::Assistant>::height;   // with the room of the live scene and the assistant
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TransientShaperEditor)
};
