// XAZA ADAPTIVE TONE - editor. Its face is described in Identity.h and drawn by the shared XAZA skin kit.
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "Visualizer.h"
#include "Assistant.h"


/** Tone curve: the shaping applied now (green) and the full-depth curve (dashed), 20 Hz .. 20 kHz, +-12 dB. */
class ToneDisplay : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit ToneDisplay (AdaptiveToneProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
private:
    AdaptiveToneProcessor& proc;
};

/** Programme level against the reference, with the resulting depth. */
class LevelMeter : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit LevelMeter (AdaptiveToneProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
private:
    AdaptiveToneProcessor& proc;
};

class AdaptiveToneEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit AdaptiveToneEditor (AdaptiveToneProcessor&);
    ~AdaptiveToneEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    struct Knob { juce::Slider s { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow }; juce::String name; std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att; };
    AdaptiveToneProcessor& proc;
    xazaui::LookAndFeel lnf;
    juce::TooltipWindow tooltips { this, 600 };
    juce::Component content;
    xazaui::Visualizer<AdaptiveToneProcessor, xazaui::Scene> visual { proc, xazaui::stage };
    xazaui::AssistBar<AdaptiveToneProcessor, xazaui::Assistant> assist { proc };
    ToneDisplay display;
    LevelMeter meter;
    juce::ComboBox preset;
    std::array<Knob, 12> knobs;   // body, bodyfreq, presence, presfreq, air, airfreq, amount, adapt, reference, speed, mix, output
    juce::ToggleButton levelComp { "LEVEL COMP" }, delta { "DELTA" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> compAtt, deltaAtt;
    juce::Rectangle<int> dispBox, meterBox, toneBox, adaptBox, outBox;
    float inPk = -120, outPk = -120;

    static constexpr int designW = 1000, designH = 600;
    static constexpr int fullW = designW + xazaui::stage.addW(), fullH = designH + xazaui::stage.addH() + xazaui::AssistBar<AdaptiveToneProcessor, xazaui::Assistant>::height;   // with the room of the live scene and the assistant
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AdaptiveToneEditor)
};
