// XAZA BAND ENHANCER - editor. Its face is described in Identity.h and drawn by the shared XAZA skin kit.
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "Visualizer.h"
#include "Assistant.h"
#include <array>



/** Curve of the selected mode and the small-signal response with the band centres. */
class CurveView : public juce::Component
{
public:
    explicit CurveView (BandEnhancerProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;

private:
    BandEnhancerProcessor& proc;
};

class BandEnhancerEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit BandEnhancerEditor (BandEnhancerProcessor&);
    ~BandEnhancerEditor() override;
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
    void setupKnob (Knob&, const char* name, const char* tip, const juce::String& paramId, juce::Colour c);

    BandEnhancerProcessor& proc;
    xazaui::LookAndFeel lnf;
    juce::TooltipWindow tooltips { this, 600 };
    juce::Component content;
    xazaui::Visualizer<BandEnhancerProcessor, xazaui::Scene> visual { proc, xazaui::stage };
    xazaui::AssistBar<BandEnhancerProcessor, xazaui::Assistant> assist { proc };
    CurveView curve { proc };
    std::array<Knob, xaza::bde::numBands> freq, amount;
    Knob width, drive, mix, output;
    juce::ComboBox mode;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> modeAtt;
    juce::ComboBox presets;
    juce::Rectangle<int> harmArea, shapeArea, sideArea;
    float colPk = -120.0f;
    float inPeak = -120.0f, outPk = -120.0f;

    static constexpr int designW = 1120, designH = 580;
    static constexpr int fullW = designW + xazaui::stage.addW(), fullH = designH + xazaui::stage.addH() + xazaui::AssistBar<BandEnhancerProcessor, xazaui::Assistant>::height;   // with the room of the live scene and the assistant
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BandEnhancerEditor)
};
