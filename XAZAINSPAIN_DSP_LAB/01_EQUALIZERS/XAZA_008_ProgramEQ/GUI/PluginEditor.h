// XAZA PROGRAM EQ - editor. XAZAINSPAIN visual identity: graphite, matte surfaces, technological green.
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


/** Response curve of the current settings (dim lines: each section alone). */
class CurveView : public juce::Component
{
public:
    explicit CurveView (ProgramEqProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    juce::Rectangle<float> plot() const { return getLocalBounds().toFloat().reduced (30.0f, 14.0f).withTrimmedBottom (6.0f); }
    float freqToX (double f) const;
    float dbToY (double db) const;
    static constexpr double fLo = 10.0, fHi = 30000.0, dbRange = 18.0;
private:
    ProgramEqProcessor& proc;
};

class ProgramEqEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit ProgramEqEditor (ProgramEqProcessor&);
    ~ProgramEqEditor() override;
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

    ProgramEqProcessor& proc;
    xazaui::LookAndFeel lnf;
    juce::TooltipWindow tooltips { this, 600 };
    juce::Component content;
    CurveView curve { proc };
    Knob lowFreq, lowBoost, lowAtten, highFreq, bandwidth, highBoost, attenFreq, highAtten, output;
    juce::ComboBox presets;
    juce::Rectangle<int> lowArea, boostArea, attenArea, sideArea;
    float inPeak = -120.0f, outPk = -120.0f;

    static constexpr int designW = 960, designH = 540;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ProgramEqEditor)
};
