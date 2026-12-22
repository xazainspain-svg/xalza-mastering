// XAZA MID SIDE - editor. XAZAINSPAIN visual identity: graphite, matte surfaces, technological green.
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"

namespace xazaui
{
    const juce::Colour background { 0xff1b1e21 }, panel { 0xff24282c }, panelEdge { 0xff31363b },
                       text { 0xffd9dee2 }, dim { 0xff8a939b }, green { 0xff2fd67b }, greenDim { 0xff1d7a49 }, warn { 0xffe0b341 }, red { 0xffe0564b };

    class LookAndFeel : public juce::LookAndFeel_V4
    {
    public:
        LookAndFeel();
        void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override;
        void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
        void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    };
}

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
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MidSideEditor)
};
