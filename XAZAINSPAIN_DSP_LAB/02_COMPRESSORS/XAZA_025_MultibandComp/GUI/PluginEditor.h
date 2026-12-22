// XAZA MULTIBAND COMP - editor. XAZAINSPAIN visual identity: graphite, matte surfaces, technological green.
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

/** Frequency strip: band regions, draggable crossovers, per-band gain-reduction meters. */
class BandDisplay : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit BandDisplay (MultibandCompProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    std::array<float, xaza::mbcomp::maxBands> gr {};   // smoothed gain reduction per band (dB, <= 0)
private:
    float xForFreq (double f) const;
    double freqForX (float x) const;
    int hitCrossover (float x) const;
    MultibandCompProcessor& proc;
    int dragging = -1;
};

class MultibandCompEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit MultibandCompEditor (MultibandCompProcessor&);
    ~MultibandCompEditor() override;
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
    struct Toggle
    {
        juce::ToggleButton button;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> attachment;
    };
    struct Choice
    {
        juce::ComboBox box;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> attachment;
    };
    struct BandUi { Toggle on, solo; Knob thr, ratio, makeup, attack, release; juce::Rectangle<int> area, curve; float level = -120.0f; };

    void setupKnob (Knob&, const juce::String& id, const juce::String& name, const juce::String& tip);
    void setupToggle (Toggle&, const juce::String& id, const juce::String& name, const juce::String& tip);
    void setupChoice (Choice&, const juce::String& id, const juce::String& tip);

    MultibandCompProcessor& proc;
    xazaui::LookAndFeel lnf;
    juce::TooltipWindow tooltips { this, 600 };
    juce::Component content;   // laid out at the design size, scaled as a whole
    BandDisplay display { proc };
    std::array<BandUi, xaza::mbcomp::maxBands> bands;
    Knob knee, detector, link, mix, output;
    Toggle delta;
    Choice numBands, stereo;
    juce::ComboBox presets;
    juce::Rectangle<int> globalArea;
    float inPeak = -120.0f, outPk = -120.0f;
    int shownBands = -1;

    static constexpr int designW = 1000, designH = 580;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MultibandCompEditor)
};
