// XAZA BUCKET DELAY - editor. Its face is described in Identity.h and drawn by the shared XAZA skin kit.
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "Visualizer.h"
#include "Assistant.h"
#include <array>



/** Predicted echo pattern (level of each repeat) and the tone of repeats 1, 2, 4, 8 (same formulas as the engine). */
class EchoView : public juce::Component
{
public:
    explicit EchoView (BucketDelayProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
private:
    BucketDelayProcessor& proc;
};

class ToneView : public juce::Component
{
public:
    explicit ToneView (BucketDelayProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
private:
    BucketDelayProcessor& proc;
};

class BucketDelayEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit BucketDelayEditor (BucketDelayProcessor&);
    ~BucketDelayEditor() override;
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

    BucketDelayProcessor& proc;
    xazaui::LookAndFeel lnf;
    juce::TooltipWindow tooltips { this, 600 };
    juce::Component content;
    xazaui::Visualizer<BucketDelayProcessor, xazaui::Scene> visual { proc, xazaui::stage };
    xazaui::AssistBar<BucketDelayProcessor, xazaui::Assistant> assist { proc };
    EchoView echoView { proc };
    ToneView toneView { proc };
    Knob timeL, timeR, feedback, lowCut, drive, modRate, modDepth, width, mix, output;
    Choice mode, stages, noteL, noteR;
    juce::ToggleButton sync;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> syncAttachment;
    juce::ComboBox presets;
    juce::Rectangle<int> timeArea, loopArea, motionArea, outArea;

    static constexpr int designW = 1240, designH = 720;
    static constexpr int fullW = designW + xazaui::stage.addW(), fullH = designH + xazaui::stage.addH() + xazaui::AssistBar<BucketDelayProcessor, xazaui::Assistant>::height;   // with the room of the live scene and the assistant
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BucketDelayEditor)
};
