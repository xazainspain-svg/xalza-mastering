// XAZA HARMONIC GENERATOR - editor. Its face is described in Identity.h and drawn by the shared XAZA skin kit.
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "Visualizer.h"
#include "Assistant.h"
#include <array>



/** Harmonic profile at the reference level (bars) and transfer curve of the generator. */
class CurveView : public juce::Component
{
public:
    explicit CurveView (HarmonicGeneratorProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;

private:
    HarmonicGeneratorProcessor& proc;
};

class HarmonicGeneratorEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit HarmonicGeneratorEditor (HarmonicGeneratorProcessor&);
    ~HarmonicGeneratorEditor() override;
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

    HarmonicGeneratorProcessor& proc;
    xazaui::LookAndFeel lnf;
    juce::TooltipWindow tooltips { this, 600 };
    juce::Component content;
    xazaui::Visualizer<HarmonicGeneratorProcessor, xazaui::Scene> visual { proc, xazaui::stage };
    xazaui::AssistBar<HarmonicGeneratorProcessor, xazaui::Assistant> assist { proc };
    CurveView curve { proc };
    std::array<Knob, xaza::hgn::numHarmonics> harm;
    Knob drive, focusLow, focusHigh, mix, output;
    juce::ComboBox route;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> routeAtt;
    juce::ComboBox presets;
    juce::Rectangle<int> harmArea, shapeArea, sideArea;
    float genPk = -120.0f;
    float inPeak = -120.0f, outPk = -120.0f;

    static constexpr int designW = 960, designH = 540;
    static constexpr int fullW = designW + xazaui::stage.addW(), fullH = designH + xazaui::stage.addH() + xazaui::AssistBar<HarmonicGeneratorProcessor, xazaui::Assistant>::height;   // with the room of the live scene and the assistant
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HarmonicGeneratorEditor)
};
