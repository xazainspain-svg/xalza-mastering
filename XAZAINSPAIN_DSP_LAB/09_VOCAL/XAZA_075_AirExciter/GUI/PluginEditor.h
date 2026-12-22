// XAZA AIR EXCITER - editor. XAZAINSPAIN visual identity: graphite, matte surfaces, technological green.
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
    ToneDisplay display;
    LevelMeter meter;
    juce::ComboBox preset;
    std::array<Knob, 9> knobs;   // midair, midfreq, highair, highfreq, sensitivity, smooth, harmonics, mix, output
    juce::Rectangle<int> dispBox, meterBox, toneBox, adaptBox, outBox;
    float inPk = -120, outPk = -120;

    static constexpr int designW = 1000, designH = 600;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AirExciterEditor)
};
