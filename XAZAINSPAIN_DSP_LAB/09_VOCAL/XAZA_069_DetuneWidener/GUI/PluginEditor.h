// XAZA DETUNE WIDENER - editor. Its face is described in Identity.h and drawn by the shared XAZA skin kit.
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "Visualizer.h"
#include "Assistant.h"
#include <array>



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
    xazaui::Visualizer<DetuneWidenerProcessor, xazaui::Scene> visual { proc, xazaui::stage };
    xazaui::AssistBar<DetuneWidenerProcessor, xazaui::Assistant> assist { proc };
    VoiceView voiceView { proc };
    FocusView focusView { proc };
    Knob detune, delay, focus, width, mix, output;
    Choice style;
    juce::ComboBox presets;
    juce::Rectangle<int> voiceArea, imageArea, outArea;

    static constexpr int designW = 1240, designH = 720;
    static constexpr int fullW = designW + xazaui::stage.addW(), fullH = designH + xazaui::stage.addH() + xazaui::AssistBar<DetuneWidenerProcessor, xazaui::Assistant>::height;   // with the room of the live scene and the assistant
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DetuneWidenerEditor)
};
