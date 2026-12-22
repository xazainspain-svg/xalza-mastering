// XAZA AB COMPARE - editor. XAZAINSPAIN visual identity: graphite, matte surfaces, technological green.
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

/** Spectrum overlay of A (mix) and B (reference after the match gain), and their difference A - B. */
class CompareDisplay : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit CompareDisplay (ABCompareProcessor& p) : proc (p) {}
    void update();   // called by the editor timer
    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent& e) override { cursorX = e.position.x; repaint(); }
    void mouseExit (const juce::MouseEvent&) override { cursorX = -1.0f; repaint(); }
private:
    float xOf (double f) const noexcept;
    ABCompareProcessor& proc;
    xaza::spec::Analyzer anA, anB;
    double fs = 0.0;
    float cursorX = -1.0f;
    juce::Rectangle<float> plot, diff;
};

class ABCompareEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit ABCompareEditor (ABCompareProcessor&);
    ~ABCompareEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void setListen (int side);
    struct Knob { juce::Slider s { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow }; juce::String name; std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att; };
    ABCompareProcessor& proc;
    xazaui::LookAndFeel lnf;
    juce::TooltipWindow tooltips { this, 600 };
    juce::Component content;
    CompareDisplay display;
    juce::ComboBox preset, match;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> matchAtt;
    std::array<Knob, 2> knobs;   // trim, fade
    juce::TextButton aButton { "A  MIX" }, bButton { "B  REFERENCE" }, resetButton { "RESET METERS" };
    juce::ToggleButton mono { "MONO" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> monoAtt;
    juce::Rectangle<int> dispBox, meterBox, ctlBox;

    static constexpr int designW = 1100, designH = 640;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ABCompareEditor)
};
