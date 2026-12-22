// XAZA RESONANCE SUPPRESSOR - editor. Its face is described in Identity.h and drawn by the shared XAZA skin kit.
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "Visualizer.h"
#include "Assistant.h"


/** Input spectrum (grey), live reduction per frequency (amber, from the top), and the Low..High/tilt region weight (green). */
class ReductionDisplay : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit ReductionDisplay (ResonanceSuppressorProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void refresh();
private:
    ResonanceSuppressorProcessor& proc;
    std::array<float, xaza::reso::curvePoints> spec {}, red {}, held {};
    float xFor (double f, float w) const;
};

class ResonanceSuppressorEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit ResonanceSuppressorEditor (ResonanceSuppressorProcessor&);
    ~ResonanceSuppressorEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    struct Knob { juce::Slider s { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow }; juce::String name; std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att; };
    ResonanceSuppressorProcessor& proc;
    xazaui::LookAndFeel lnf;
    juce::TooltipWindow tooltips { this, 600 };
    juce::Component content;
    xazaui::Visualizer<ResonanceSuppressorProcessor, xazaui::Scene> visual { proc, xazaui::stage };
    xazaui::AssistBar<ResonanceSuppressorProcessor, xazaui::Assistant> assist { proc };
    ReductionDisplay display;
    juce::ComboBox preset, detection;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> detAtt;
    std::array<Knob, 11> knobs;   // depth, amount, selectivity, width, attack, release, low, high, tilt, mix, output
    juce::ToggleButton delta { "DELTA" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> deltaAtt;
    juce::Rectangle<int> dispBox, mainBox, timeBox, rangeBox, outBox;
    float inPk = -120, outPk = -120, maxRed = 0;

    static constexpr int designW = 1000, designH = 600;
    static constexpr int fullW = designW + xazaui::stage.addW(), fullH = designH + xazaui::stage.addH() + xazaui::AssistBar<ResonanceSuppressorProcessor, xazaui::Assistant>::height;   // with the room of the live scene and the assistant
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ResonanceSuppressorEditor)
};
