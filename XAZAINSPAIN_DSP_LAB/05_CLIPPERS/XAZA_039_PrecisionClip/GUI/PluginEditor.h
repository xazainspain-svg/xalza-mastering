// XAZA PRECISION CLIP - editor. XAZAINSPAIN visual identity: graphite, matte surfaces, technological green.
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"

namespace xazaui
{
    const juce::Colour background { 0xff1b1e21 }, panel { 0xff24282c }, panelEdge { 0xff31363b },
                       text { 0xffd9dee2 }, dim { 0xff8a939b }, green { 0xff2fd67b }, greenDim { 0xff1d7a49 }, warn { 0xffe0b341 };

    class LookAndFeel : public juce::LookAndFeel_V4
    {
    public:
        LookAndFeel();
        void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override;
        void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
        void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    };
}

class PrecisionClipEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit PrecisionClipEditor (PrecisionClipProcessor&);
    ~PrecisionClipEditor() override;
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

    void setupKnob (Knob&, const char* id, const char* name);
    void setupToggle (Toggle&, const char* id, const char* name);
    void setupChoice (Choice&, const char* id);

    PrecisionClipProcessor& proc;
    xazaui::LookAndFeel lnf;
    juce::Component content;   // laid out at the design size, scaled as a whole
    Knob input, ceiling, knee, asym, output, mix;
    Toggle adaa, delta, match, guard;
    Choice curve, os, stereo;
    juce::ComboBox presets;
    juce::Rectangle<int> curveArea, historyArea, meterArea;
    float inPeak = -120.0f, outTp = -120.0f, depth = 0.0f, clipPct = 0.0f, guardDb = 0.0f;
    std::array<float, PrecisionClipProcessor::historySize> hist {};

    static constexpr int designW = 900, designH = 470;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PrecisionClipEditor)
};
