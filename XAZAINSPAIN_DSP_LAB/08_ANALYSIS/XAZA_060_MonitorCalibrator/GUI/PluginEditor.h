// XAZA MONITOR CALIBRATOR - editor. Its face is described in Identity.h and drawn by the shared XAZA skin kit.
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "Visualizer.h"
#include "Assistant.h"
#include <array>



/** Measured (smoothed, normalised), target, correction and predicted result, 20 Hz - 20 kHz. */
class CurveView : public juce::Component
{
public:
    explicit CurveView (MonitorCalibratorProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    /** Recomputes the curves when the parameters or the measurement changed (message thread). */
    void update();

private:
    MonitorCalibratorProcessor& proc;
    xaza::mcal::Params last;
    bool hasLast = false;
    int lastPoints = -1;
    double lastHz0 = 0.0, lastFs = 0.0;
    std::vector<double> meas, corr, work;
    bool haveMeas = false;
};

class MonitorCalibratorEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit MonitorCalibratorEditor (MonitorCalibratorProcessor&);
    ~MonitorCalibratorEditor() override;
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
    void loadFile();

    MonitorCalibratorProcessor& proc;
    xazaui::LookAndFeel lnf;
    juce::TooltipWindow tooltips { this, 600 };
    juce::Component content;
    xazaui::Visualizer<MonitorCalibratorProcessor, xazaui::Scene> visual { proc, xazaui::stage };
    xazaui::AssistBar<MonitorCalibratorProcessor, xazaui::Assistant> assist { proc };
    CurveView curve { proc };
    Knob amount, maxBoost, maxCut, tilt, low, high;
    Choice smoothing, phase;
    juce::ToggleButton enabled { "CORRECTION" }, safeGain { "SAFE GAIN" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> enabledAtt, safeGainAtt;
    juce::TextButton loadButton { "LOAD MEASUREMENT" }, clearButton { "CLEAR" };
    std::unique_ptr<juce::FileChooser> chooser;
    juce::String status;
    juce::ComboBox presets;
    juce::Rectangle<int> shapeArea, rangeArea, sideArea;
    float inPeak = -120.0f, outPk = -120.0f;

    static constexpr int designW = 1120, designH = 600;
    static constexpr int fullW = designW + xazaui::stage.addW(), fullH = designH + xazaui::stage.addH() + xazaui::AssistBar<MonitorCalibratorProcessor, xazaui::Assistant>::height;   // with the room of the live scene and the assistant
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MonitorCalibratorEditor)
};
