// XAZA DE-ESSER - editor. XAZAINSPAIN visual identity: graphite, matte surfaces, technological green.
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

/** Scrolling view (last 2 s): detector band level (grey, relative or absolute) and the reduction applied (amber). */
class ReductionHistory : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit ReductionHistory (xaza::deess::Engine& e) : engine (e) {}
    void paint (juce::Graphics&) override;
    void refresh();
    float thresholdDb = -12.0f;
    bool relative = true;
private:
    xaza::deess::Engine& engine;
    std::vector<float> gain, level;
};

class DeEsserEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit DeEsserEditor (DeEsserProcessor&);
    ~DeEsserEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    struct Knob { juce::Slider s { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow }; juce::String name; std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att; };
    DeEsserProcessor& proc;
    xazaui::LookAndFeel lnf;
    juce::TooltipWindow tooltips { this, 600 };
    juce::Component content;
    ReductionHistory history;
    juce::ComboBox preset, mode, detect;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> modeAtt, detectAtt;
    std::array<Knob, 7> knobs;   // freq, width, threshold, ratio, range, release, output
    juce::ToggleButton lookahead { "LOOKAHEAD" }, listen { "LISTEN" }, delta { "DELTA" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> laAtt, listenAtt, deltaAtt;
    juce::Rectangle<int> detBox, dynBox, outBox, histBox;
    float inPk = -120, outPk = -120, red = 0;

    static constexpr int designW = 940, designH = 580;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DeEsserEditor)
};
