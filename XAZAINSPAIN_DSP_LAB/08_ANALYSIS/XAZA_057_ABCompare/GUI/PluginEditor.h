// XAZA AB COMPARE - editor. Its face is described in Identity.h and drawn by the shared XAZA skin kit.
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "Visualizer.h"
#include "Assistant.h"


/** Spectrum overlay of A (mix) and B (reference after the match gain), and their difference A - B. */
class CompareDisplay : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit CompareDisplay (ABCompareProcessor& p) : proc (p) {}
    void update();   // called by the editor timer
    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent& e) override { cursorX = e.position.x; repaint(); }
    void mouseExit (const juce::MouseEvent&) override { cursorX = -1.0f; repaint(); }
private:
    float xOf (double f) const noexcept;
    ABCompareProcessor& proc;
    xaza::spec::Analyzer anA, anB;
    double fs = 0.0;
    float cursorX = -1.0f;
    juce::Rectangle<float> plot, diff;
};

class ABCompareEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit ABCompareEditor (ABCompareProcessor&);
    ~ABCompareEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void setListen (int side);
    struct Knob { juce::Slider s { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow }; juce::String name; std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att; };
    ABCompareProcessor& proc;
    xazaui::LookAndFeel lnf;
    juce::TooltipWindow tooltips { this, 600 };
    juce::Component content;
    xazaui::Visualizer<ABCompareProcessor, xazaui::Scene> visual { proc, xazaui::stage };
    xazaui::AssistBar<ABCompareProcessor, xazaui::Assistant> assist { proc };
    CompareDisplay display;
    juce::ComboBox preset, match;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> matchAtt;
    std::array<Knob, 2> knobs;   // trim, fade
    juce::TextButton aButton { "A  MIX" }, bButton { "B  REFERENCE" }, resetButton { "RESET METERS" };
    juce::ToggleButton mono { "MONO" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> monoAtt;
    juce::Rectangle<int> dispBox, meterBox, ctlBox;

    static constexpr int designW = 1100, designH = 640;
    static constexpr int fullW = designW + xazaui::stage.addW(), fullH = designH + xazaui::stage.addH() + xazaui::AssistBar<ABCompareProcessor, xazaui::Assistant>::height;   // with the room of the live scene and the assistant
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ABCompareEditor)
};
