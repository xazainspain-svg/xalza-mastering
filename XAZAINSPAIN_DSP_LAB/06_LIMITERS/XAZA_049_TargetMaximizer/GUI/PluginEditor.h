// XAZA TARGET MAXIMIZER - editor. XAZAINSPAIN visual identity: graphite, matte surfaces, technological green.
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include <array>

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


/** Gain reduction and auto gain (bars) and short-term loudness history against the target. */
class CurveView : public juce::Component
{
public:
    explicit CurveView (TargetMaximizerProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    /** One history point per editor tick (30 Hz): gain reduction (dB) and short-term loudness (LUFS). */
    void push (float gr1, float gr2) { h1[(size_t) pos] = gr1; h2[(size_t) pos] = gr2; pos = (pos + 1) % histLen; }

private:
    static constexpr int histLen = 300;   // 10 s
    std::array<float, histLen> h1 {}, h2 {};
    int pos = 0;
    TargetMaximizerProcessor& proc;
};

class TargetMaximizerEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit TargetMaximizerEditor (TargetMaximizerProcessor&);
    ~TargetMaximizerEditor() override;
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
    void setupKnob (Knob&, const char* name, const char* tip, const juce::String& paramId, juce::Colour c);

    TargetMaximizerProcessor& proc;
    xazaui::LookAndFeel lnf;
    juce::TooltipWindow tooltips { this, 600 };
    juce::Component content;
    CurveView curve { proc };
    Knob gain, release, target, ceiling, link;
    juce::ComboBox style;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> styleAtt;
    juce::Label styleLabel;
    juce::ToggleButton autoBtn { "AUTO GAIN" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> autoAtt;
    juce::TextButton resetBtn { "RESET" };
    juce::ToggleButton delta { "DELTA" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> deltaAtt;
    juce::ComboBox presets;
    juce::Rectangle<int> harmArea, shapeArea, sideArea;
    float inPeak = -120.0f, outPk = -120.0f;

    static constexpr int designW = 1120, designH = 580;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TargetMaximizerEditor)
};
