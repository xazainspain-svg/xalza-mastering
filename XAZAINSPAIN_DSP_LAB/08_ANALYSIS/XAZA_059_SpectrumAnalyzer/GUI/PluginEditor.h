// XAZA SPECTRUM ANALYZER - editor. XAZAINSPAIN visual identity: graphite, matte surfaces, technological green.
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"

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

/** Log-frequency spectrum: averaged curve (filled), peak hold, long-term curve, cursor readout.
    Runs the analyser on the message thread from the samples the audio thread captured. */
class SpectrumDisplay : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit SpectrumDisplay (SpectrumAnalyzerProcessor& p) : proc (p) {}
    void update (bool frozen);   // called by the editor timer
    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override { cursorX = -1.0f; repaint(); }
    void mouseDoubleClick (const juce::MouseEvent&) override { an.resetPeak(); repaint(); }
    void resetPeak() { an.resetPeak(); }
    void resetLongTerm() { an.resetIntegrated(); }
private:
    float xOf (double f) const noexcept;
    double fOf (float x) const noexcept;
    float yOf (double db) const noexcept;
    SpectrumAnalyzerProcessor& proc;
    xaza::spec::Analyzer an;
    int fftN = 0; double fs = 0.0;
    double octFrac = 12.0, slope = 4.5, rangeDb = 90.0;
    bool showPeak = true, showLong = false;
    float cursorX = -1.0f;
    juce::Rectangle<float> plot;
};

class SpectrumAnalyzerEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit SpectrumAnalyzerEditor (SpectrumAnalyzerProcessor&);
    ~SpectrumAnalyzerEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    using ComboAtt = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using ButtonAtt = juce::AudioProcessorValueTreeState::ButtonAttachment;
    struct Knob { juce::Slider s { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow }; juce::String name; std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att; };
    struct Combo { juce::ComboBox c; juce::String name; std::unique_ptr<ComboAtt> att; };
    SpectrumAnalyzerProcessor& proc;
    xazaui::LookAndFeel lnf;
    juce::TooltipWindow tooltips { this, 600 };
    juce::Component content;
    SpectrumDisplay display;
    juce::ComboBox preset;
    std::array<Combo, 4> combos;   // fft, smoothing, channel, range
    std::array<Knob, 2> knobs;     // average, slope
    juce::ToggleButton peakHold { "PEAK HOLD" }, longTerm { "LONG-TERM" }, freeze { "FREEZE" };
    juce::TextButton resetPeak { "RESET PEAK" }, resetLong { "RESET LONG-TERM" };
    std::unique_ptr<ButtonAtt> peakAtt, longAtt;
    juce::Rectangle<int> dispBox, ctlBox;
    float inPk = -120;

    static constexpr int designW = 1000, designH = 600;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SpectrumAnalyzerEditor)
};
