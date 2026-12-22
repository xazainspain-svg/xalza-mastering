// XAZA MULTIBAND IMAGER - editor. XAZAINSPAIN visual identity: graphite, matte surfaces, technological green.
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
    ImageDisplay display;
    juce::ComboBox preset;
    std::array<Knob, 13> knobs;   // f1, f2, f3, w1, a1, w2, a2, w3, a3, w4, a4, size, output
    juce::Rectangle<int> dispBox, xoBox, bandBox, outBox;
    float inPk = -120, outPk = -120;

    static constexpr int designW = 1040, designH = 620;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MultibandImagerEditor)
};
