// XAZA TONAL BALANCE - editor. Its face is described in Identity.h and drawn by the shared XAZA skin kit.
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "Visualizer.h"
#include "Assistant.h"


/** Measured balance (grey bars), target tilt (green line) and the correction being applied (amber curve), per 1/3 octave. */
class BalanceDisplay : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit BalanceDisplay (TonalBalanceProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void refresh();
private:
    TonalBalanceProcessor& proc;
    std::array<float, xaza::tonal::maxBands> meas {}, tgt {}, app {};
    int bands = 0;
    bool open = false;
};

class TonalBalanceEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit TonalBalanceEditor (TonalBalanceProcessor&);
    ~TonalBalanceEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    struct Knob { juce::Slider s { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow }; juce::String name; std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att; };
    TonalBalanceProcessor& proc;
    xazaui::LookAndFeel lnf;
    juce::TooltipWindow tooltips { this, 600 };
    juce::Component content;
    xazaui::Visualizer<TonalBalanceProcessor, xazaui::Scene> visual { proc, xazaui::stage };
    xazaui::AssistBar<TonalBalanceProcessor, xazaui::Assistant> assist { proc };
    BalanceDisplay display;
    juce::ComboBox preset;
    std::array<Knob, 11> knobs;   // amount, tilt, boost, cut, speed, resolution, low, high, gate, mix, output
    juce::ToggleButton hold { "HOLD" }, delta { "DELTA" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> holdAtt, deltaAtt;
    juce::Rectangle<int> dispBox, mainBox, timeBox, rangeBox, outBox;
    float inPk = -120, outPk = -120;

    static constexpr int designW = 1000, designH = 600;
    static constexpr int fullW = designW + xazaui::stage.addW(), fullH = designH + xazaui::stage.addH() + xazaui::AssistBar<TonalBalanceProcessor, xazaui::Assistant>::height;   // with the room of the live scene and the assistant
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TonalBalanceEditor)
};
