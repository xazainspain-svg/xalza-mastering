// XAZA STEREO WIDENER - editor. Its face is described in Identity.h and drawn by the shared XAZA skin kit.
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "Visualizer.h"
#include "Assistant.h"


/** Vector scope of the output (mid up, side across) with input/output correlation bars. */
class ScopeDisplay : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit ScopeDisplay (StereoWidenerProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
private:
    StereoWidenerProcessor& proc;
};

class StereoWidenerEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit StereoWidenerEditor (StereoWidenerProcessor&);
    ~StereoWidenerEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    struct Knob { juce::Slider s { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow }; juce::String name; std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att; };
    StereoWidenerProcessor& proc;
    xazaui::LookAndFeel lnf;
    juce::TooltipWindow tooltips { this, 600 };
    juce::Component content;
    xazaui::Visualizer<StereoWidenerProcessor, xazaui::Scene> visual { proc, xazaui::stage };
    xazaui::AssistBar<StereoWidenerProcessor, xazaui::Assistant> assist { proc };
    ScopeDisplay display;
    juce::ComboBox preset, mode;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> modeAtt;
    std::array<Knob, 7> knobs;   // amount, delay, size, lowcut, highcut, width, output
    juce::Rectangle<int> dispBox, wideBox, rangeBox, outBox;
    float inPk = -120, outPk = -120, inCorr = 1, outCorr = 1;

    static constexpr int designW = 1000, designH = 600;
    static constexpr int fullW = designW + xazaui::stage.addW(), fullH = designH + xazaui::stage.addH() + xazaui::AssistBar<StereoWidenerProcessor, xazaui::Assistant>::height;   // with the room of the live scene and the assistant
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StereoWidenerEditor)
};
