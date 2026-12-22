// XAZA DETUNE WIDENER - editor. XAZAINSPAIN visual identity: graphite, matte surfaces, technological green.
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


/** Voice map (pitch, delay, pan) and the focus high-pass response of the voices. */
class VoiceView : public juce::Component
{
public:
    explicit VoiceView (DetuneWidenerProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
private:
    DetuneWidenerProcessor& proc;
};

class FocusView : public juce::Component
{
public:
    explicit FocusView (DetuneWidenerProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
private:
    DetuneWidenerProcessor& proc;
};

class DetuneWidenerEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit DetuneWidenerEditor (DetuneWidenerProcessor&);
    ~DetuneWidenerEditor() override;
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
    struct Choice
    {
        juce::ComboBox box;
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> attachment;
    };
    void setupKnob (Knob&, const char* name, const char* tip, const juce::String& paramId, juce::Colour c);
    void setupChoice (Choice&, const char* name, const char* tip, const juce::String& paramId);

    DetuneWidenerProcessor& proc;
    xazaui::LookAndFeel lnf;
    juce::TooltipWindow tooltips { this, 600 };
    juce::Component content;
    VoiceView voiceView { proc };
    FocusView focusView { proc };
    Knob detune, delay, focus, width, mix, output;
    Choice style;
    juce::ComboBox presets;
    juce::Rectangle<int> voiceArea, imageArea, outArea;

    static constexpr int designW = 1240, designH = 720;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DetuneWidenerEditor)
};
