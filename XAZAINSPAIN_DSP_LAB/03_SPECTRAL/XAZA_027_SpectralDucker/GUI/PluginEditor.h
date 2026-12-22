// XAZA SPECTRAL DUCKER - editor. Its face is described in Identity.h and drawn by the shared XAZA skin kit.
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "Visualizer.h"
#include "Assistant.h"


/** Per 1/3 octave: main level (grey), sidechain level (green) and the cut applied to the main signal (amber, from the top). */
class DuckDisplay : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit DuckDisplay (SpectralDuckerProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void refresh();
private:
    SpectralDuckerProcessor& proc;
    std::array<float, xaza::duck::maxBands> mainLv {}, scLv {}, cut {}, held {};
    int bands = 0;
    bool hasSc = false;
};

class SpectralDuckerEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit SpectralDuckerEditor (SpectralDuckerProcessor&);
    ~SpectralDuckerEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    struct Knob { juce::Slider s { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow }; juce::String name; std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att; };
    SpectralDuckerProcessor& proc;
    xazaui::LookAndFeel lnf;
    juce::TooltipWindow tooltips { this, 600 };
    juce::Component content;
    xazaui::Visualizer<SpectralDuckerProcessor, xazaui::Scene> visual { proc, xazaui::stage };
    xazaui::AssistBar<SpectralDuckerProcessor, xazaui::Assistant> assist { proc };
    DuckDisplay display;
    juce::ComboBox preset;
    std::array<Knob, 10> knobs;   // amount, threshold, range, attack, release, resolution, low, high, mix, output
    juce::ToggleButton delta { "DELTA" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> deltaAtt;
    juce::Rectangle<int> dispBox, mainBox, timeBox, rangeBox, outBox;
    float inPk = -120, outPk = -120, scPk = -120;

    static constexpr int designW = 1000, designH = 600;
    static constexpr int fullW = designW + xazaui::stage.addW(), fullH = designH + xazaui::stage.addH() + xazaui::AssistBar<SpectralDuckerProcessor, xazaui::Assistant>::height;   // with the room of the live scene and the assistant
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SpectralDuckerEditor)
};
