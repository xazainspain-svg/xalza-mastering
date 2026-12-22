// XAZA MID SIDE - editor. Its face is described in Identity.h and drawn by the shared XAZA skin kit.
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "Visualizer.h"
#include "Assistant.h"


/** Goniometer (Lissajous, M up / S sideways) with correlation bar. */
class Goniometer : public juce::Component
{
public:
    explicit Goniometer (xaza::ms::Engine& e) : engine (e) {}
    void paint (juce::Graphics&) override;
    void refresh();
private:
    xaza::ms::Engine& engine;
    std::vector<juce::Point<float>> pts;
};

class MidSideEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit MidSideEditor (MidSideProcessor&);
    ~MidSideEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    MidSideProcessor& proc;
    xazaui::LookAndFeel lnf;
    juce::TooltipWindow tooltips { this, 600 };
    juce::Component content;
    xazaui::Visualizer<MidSideProcessor, xazaui::Scene> visual { proc, xazaui::stage };
    xazaui::AssistBar<MidSideProcessor, xazaui::Assistant> assist { proc };
    Goniometer scope;
    juce::ComboBox preset;
    struct Knob { juce::Slider s { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow }; juce::String name; std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att; };
    std::array<Knob, 6> knobs;   // mid, side, width, balance, monohz, output
    juce::ToggleButton monoBass { "MONO BASS" }, swap { "SWAP L/R" }, invL { "INVERT L" }, invR { "INVERT R" }, inMs { "IN M/S" }, outMs { "OUT M/S" };
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>> buttonAtts;
    std::array<juce::TextButton, 3> listen;
    juce::Rectangle<int> scopeBox, knobBox, meterBox, routeBox;
    float corrIn = 0, corrOut = 0, midDb = -120, sideDb = -120, smDb = -120, monoDb = 0, bal = 0;

    static constexpr int designW = 980, designH = 560;
    static constexpr int fullW = designW + xazaui::stage.addW(), fullH = designH + xazaui::stage.addH() + xazaui::AssistBar<MidSideProcessor, xazaui::Assistant>::height;   // with the room of the live scene and the assistant
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MidSideEditor)
};
