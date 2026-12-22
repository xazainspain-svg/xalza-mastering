// XAZA MONITOR CALIBRATOR - editor. XAZAINSPAIN visual identity: graphite, matte surfaces, technological green.
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include <array>

namespace xazaui
{
    const juce::Colour background { 0xff1b1e21 }, panel { 0xff24282c }, panelEdge { 0xff31363b },
                       text { 0xffd9dee2 }, dim { 0xff8a939b }, green { 0xff2fd67b }, greenDim { 0xff1d7a49 }, warn { 0xffe0b341 }, red { 0xffe0564b };

    class LookAndFeel : public juce::LookAndFeel_V4
    {
    public:
        LookAndFeel();
        void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override;
        void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
        void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    };
}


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
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MonitorCalibratorEditor)
};
