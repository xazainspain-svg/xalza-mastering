// XAZA VINTAGE VERB - editor. Its face is described in Identity.h and drawn by the shared XAZA skin kit.
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "Visualizer.h"
#include "Assistant.h"
#include <array>



/** Predicted RT60 against frequency (from the loop gains and filters) and the early-reflection pattern. */
class DecayView : public juce::Component
{
public:
    explicit DecayView (VintageVerbProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
private:
    VintageVerbProcessor& proc;
};

class EarlyView : public juce::Component
{
public:
    explicit EarlyView (VintageVerbProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
private:
    VintageVerbProcessor& proc;
};

class VintageVerbEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit VintageVerbEditor (VintageVerbProcessor&);
    ~VintageVerbEditor() override;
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

    VintageVerbProcessor& proc;
    xazaui::LookAndFeel lnf;
    juce::TooltipWindow tooltips { this, 600 };
    juce::Component content;
    xazaui::Visualizer<VintageVerbProcessor, xazaui::Scene> visual { proc, xazaui::stage };
    xazaui::AssistBar<VintageVerbProcessor, xazaui::Assistant> assist { proc };
    DecayView decayView { proc };
    EarlyView earlyView { proc };
    Knob midDecay, bassDecay, crossover, trebleCut, predelay, diffusion, depth, bandwidth, width, mix, output;
    Choice program, bits;
    juce::ComboBox presets;
    juce::Rectangle<int> spaceArea, toneArea, motionArea, outArea;

    static constexpr int designW = 1240, designH = 720;
    static constexpr int fullW = designW + xazaui::stage.addW(), fullH = designH + xazaui::stage.addH() + xazaui::AssistBar<VintageVerbProcessor, xazaui::Assistant>::height;   // with the room of the live scene and the assistant
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VintageVerbEditor)
};
