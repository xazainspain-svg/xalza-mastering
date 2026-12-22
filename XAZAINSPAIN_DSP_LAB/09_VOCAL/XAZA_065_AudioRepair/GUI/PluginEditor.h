// XAZA AUDIO REPAIR - editor. Its face is described in Identity.h and drawn by the shared XAZA skin kit.
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "Visualizer.h"
#include "Assistant.h"
#include <array>



/** Spectrum of the input (grey), the output (green) and the noise estimate (amber), long-term smoothed. */
class SpectrumView : public juce::Component
{
public:
    explicit SpectrumView (AudioRepairProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void update();

private:
    juce::Rectangle<float> plotArea() const { return getLocalBounds().toFloat().reduced (12.0f, 8.0f).withTrimmedTop (20.0f).withTrimmedLeft (40.0f).withTrimmedBottom (14.0f); }
    AudioRepairProcessor& proc;
    std::vector<float> in, out, nz;
};

class AudioRepairEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit AudioRepairEditor (AudioRepairProcessor&);
    ~AudioRepairEditor() override;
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
    void setupKnob (Knob&, const char* name, const char* tip, const juce::String& paramId, juce::Colour c);
    void setupToggle (Toggle&, const char* text, const char* tip, const juce::String& paramId);
    void setupChoice (Choice&, const char* tip, const juce::String& paramId);

    AudioRepairProcessor& proc;
    xazaui::LookAndFeel lnf;
    juce::TooltipWindow tooltips { this, 600 };
    juce::Component content;
    xazaui::Visualizer<AudioRepairProcessor, xazaui::Scene> visual { proc, xazaui::stage };
    xazaui::AssistBar<AudioRepairProcessor, xazaui::Assistant> assist { proc };
    SpectrumView spectrum { proc };
    Knob clipLevel, clickSens, humHarm, reduction, noiseSens, output;
    Toggle declipOn, declickOn, dehumOn, denoiseOn, learn, listen;
    Choice humFreq, noiseMode;
    juce::TextButton clearProfile { "CLEAR PROFILE" }, resetCount { "RESET COUNT" };
    juce::ComboBox presets;
    juce::Rectangle<int> clipArea, clickArea, humArea, noiseArea, outArea;

    static constexpr int designW = 1240, designH = 720;
    static constexpr int fullW = designW + xazaui::stage.addW(), fullH = designH + xazaui::stage.addH() + xazaui::AssistBar<AudioRepairProcessor, xazaui::Assistant>::height;   // with the room of the live scene and the assistant
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AudioRepairEditor)
};
