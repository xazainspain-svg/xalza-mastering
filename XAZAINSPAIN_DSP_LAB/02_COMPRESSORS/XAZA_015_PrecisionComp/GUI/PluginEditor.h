// XAZA PRECISION COMP - editor. XAZAINSPAIN visual identity: graphite, matte surfaces, technological green.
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

class PrecisionCompEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit PrecisionCompEditor (PrecisionCompProcessor&);
    ~PrecisionCompEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;

    struct Knob
    {
        juce::Slider slider { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow };
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };
    struct Toggle
    {
        juce::ToggleButton button;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> attachment;
    };
    struct Choice
    {
        juce::ComboBox box;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> attachment;
    };

    void setupKnob (Knob&, const char* id, const char* name, const char* tip);
    void setupToggle (Toggle&, const char* id, const char* name, const char* tip);
    void setupChoice (Choice&, const char* id, const char* tip);

    PrecisionCompProcessor& proc;
    xazaui::LookAndFeel lnf;
    juce::TooltipWindow tooltips { this, 600 };
    juce::Component content;   // laid out at the design size, scaled as a whole
    Knob threshold, ratio, knee, range, attack, release, lookahead, scHpf, scLpf, link, output, mix;
    Toggle audition, autoGain;
    Choice style;
    float needle = 0.0f;   // displayed gain reduction of the needle meter (300 ms integration)
    juce::ComboBox presets;
    juce::Rectangle<int> curveArea, historyArea, meterArea;
    float inPeak = -120.0f, outPk = -120.0f, gr = 0.0f, detDb = -120.0f, grHold = 0.0f;
    int grHoldFrames = 0;
    struct Point3 { float in, out, gr; };
    std::array<Point3, PrecisionCompProcessor::historySize> hist {};

    static constexpr int designW = 960, designH = 520;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PrecisionCompEditor)
};
