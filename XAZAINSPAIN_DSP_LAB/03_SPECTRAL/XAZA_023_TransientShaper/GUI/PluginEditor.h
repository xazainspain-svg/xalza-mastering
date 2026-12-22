// XAZA TRANSIENT SHAPER - editor. XAZAINSPAIN visual identity: graphite, matte surfaces, technological green.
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
    GainHistory history;
    juce::ComboBox preset;
    std::array<Knob, 9> knobs;   // attack, sustain, atktime, sustime, range, focus, link, mix, output
    juce::ToggleButton delta { "DELTA" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> deltaAtt;
    juce::Rectangle<int> mainBox, timeBox, outBox, histBox;
    float inPk = -120, outPk = -120;

    static constexpr int designW = 940, designH = 560;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TransientShaperEditor)
};
