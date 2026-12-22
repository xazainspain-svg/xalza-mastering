// XAZA TRANSPARENT COMP - editor. Its face is described in Identity.h and drawn by the shared XAZA skin kit.
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "Visualizer.h"
#include "Assistant.h"


class TransparentCompEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit TransparentCompEditor (TransparentCompProcessor&);
    ~TransparentCompEditor() override;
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

    TransparentCompProcessor& proc;
    xazaui::LookAndFeel lnf;
    juce::TooltipWindow tooltips { this, 600 };
    juce::Component content;   // laid out at the design size, scaled as a whole
    xazaui::Visualizer<TransparentCompProcessor, xazaui::Scene> visual { proc, xazaui::stage };
    xazaui::AssistBar<TransparentCompProcessor, xazaui::Assistant> assist { proc };
    Knob threshold, ratio, knee, attack, release, autorel, detector, schpf, link, makeup, mix, output;
    Toggle automakeup, delta;
    Choice stereo;
    juce::ComboBox presets;
    juce::Rectangle<int> curveArea, historyArea, meterArea;
    float inPeak = -120.0f, outPk = -120.0f, gr = 0.0f, detDb = -120.0f, grHold = 0.0f;
    int grHoldFrames = 0;
    struct Point3 { float in, out, gr; };
    std::array<Point3, TransparentCompProcessor::historySize> hist {};

    static constexpr int designW = 960, designH = 520;
    static constexpr int fullW = designW + xazaui::stage.addW(), fullH = designH + xazaui::stage.addH() + xazaui::AssistBar<TransparentCompProcessor, xazaui::Assistant>::height;   // with the room of the live scene and the assistant
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TransparentCompEditor)
};
