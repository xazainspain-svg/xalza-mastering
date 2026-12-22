// XAZA BASS STEREO - editor. XAZAINSPAIN visual identity: graphite, matte surfaces, technological green.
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
    BandDisplay display;
    juce::ComboBox preset, listen;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> listenAtt;
    std::array<Knob, 8> knobs;   // f1, f2, f3, w1, w2, w3, w4, output
    juce::Rectangle<int> dispBox, xoBox, widthBox, outBox;
    float inPk = -120, outPk = -120;

    static constexpr int designW = 1000, designH = 600;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BassStereoEditor)
};
