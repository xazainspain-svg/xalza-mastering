// XAZA MASTER SUITE - editor. XAZAINSPAIN visual identity: graphite, matte surfaces, technological green.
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

/** View of the selected module: EQ curve, compressor transfer curve, or the module's meters. */
class ModuleView : public juce::Component
{
public:
    explicit ModuleView (MasterSuiteProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    int module = 1;
private:
    MasterSuiteProcessor& proc;
};

/** Output loudness (058 engine) and gain reduction of the dynamics modules. */
class OutputMeter : public juce::Component
{
public:
    explicit OutputMeter (MasterSuiteProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
private:
    MasterSuiteProcessor& proc;
};

class MasterSuiteEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit MasterSuiteEditor (MasterSuiteProcessor&);
    ~MasterSuiteEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void selectModule (int m);

private:
    void timerCallback() override;
    struct Knob { juce::Slider s { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow }; juce::String name; int module = 0;
                  std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att; };
    MasterSuiteProcessor& proc;
    xazaui::LookAndFeel lnf;
    juce::TooltipWindow tooltips { this, 600 };
    juce::Component content;
    ModuleView view;
    OutputMeter meter;
    juce::ComboBox preset;
    std::array<juce::ComboBox, 6> slots;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>, 6> slotAtt;
    std::array<juce::TextButton, 6> tabs;
    std::array<juce::ToggleButton, 6> onButtons;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>, 6> onAtt;
    juce::ToggleButton eqAuto { "AUTO GAIN" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> eqAutoAtt;
    std::vector<std::unique_ptr<Knob>> knobs;
    std::unique_ptr<Knob> outKnob;
    juce::Rectangle<int> chainBox, moduleBox, meterBox;
    int selected = 1;
    float inPk = -120, outPk = -120;

    static constexpr int designW = 1200, designH = 700;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MasterSuiteEditor)
};
