// XAZA DE-ESSER - editor. Its face is described in Identity.h and drawn by the shared XAZA skin kit.
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "Visualizer.h"
#include "Assistant.h"


/** Scrolling view (last 2 s): detector band level (grey, relative or absolute) and the reduction applied (amber). */
class ReductionHistory : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit ReductionHistory (xaza::deess::Engine& e) : engine (e) {}
    void paint (juce::Graphics&) override;
    void refresh();
    float thresholdDb = -12.0f;
    bool relative = true;
private:
    xaza::deess::Engine& engine;
    std::vector<float> gain, level;
};

class DeEsserEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit DeEsserEditor (DeEsserProcessor&);
    ~DeEsserEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    struct Knob { juce::Slider s { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow }; juce::String name; std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att; };
    DeEsserProcessor& proc;
    xazaui::LookAndFeel lnf;
    juce::TooltipWindow tooltips { this, 600 };
    juce::Component content;
    xazaui::Visualizer<DeEsserProcessor, xazaui::Scene> visual { proc, xazaui::stage };
    xazaui::AssistBar<DeEsserProcessor, xazaui::Assistant> assist { proc };
    ReductionHistory history;
    juce::ComboBox preset, mode, detect;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> modeAtt, detectAtt;
    std::array<Knob, 7> knobs;   // freq, width, threshold, ratio, range, release, output
    juce::ToggleButton lookahead { "LOOKAHEAD" }, listen { "LISTEN" }, delta { "DELTA" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> laAtt, listenAtt, deltaAtt;
    juce::Rectangle<int> detBox, dynBox, outBox, histBox;
    float inPk = -120, outPk = -120, red = 0;

    static constexpr int designW = 940, designH = 580;
    static constexpr int fullW = designW + xazaui::stage.addW(), fullH = designH + xazaui::stage.addH() + xazaui::AssistBar<DeEsserProcessor, xazaui::Assistant>::height;   // with the room of the live scene and the assistant
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DeEsserEditor)
};
