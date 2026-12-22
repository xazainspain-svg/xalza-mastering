// XAZA TONE EQ - editor. XAZAINSPAIN visual identity: graphite, matte surfaces, technological green.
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


/** Curve of the four bands with draggable nodes (drag: frequency / gain inside the band's range,
    wheel: width). Green = Mid (or both channels), amber = Side when a band is routed. */
class CurveView : public juce::Component
{
public:
    explicit CurveView (ToneEqProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    juce::Rectangle<float> plot() const { return getLocalBounds().toFloat().reduced (30.0f, 14.0f).withTrimmedBottom (6.0f); }
    float freqToX (double f) const;
    double xToFreq (float x) const;
    float dbToY (double db) const;
    double yToDb (float y) const;
    static constexpr double fLo = 20.0, fHi = 30000.0, dbRange = 12.0;

private:
    int hitBand (juce::Point<float>) const;
    void setParam (const juce::String& id, float value);
    ToneEqProcessor& proc;
    int dragging = -1;
};

class ToneEqEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit ToneEqEditor (ToneEqProcessor&);
    ~ToneEqEditor() override;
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
    struct Column
    {
        Knob gain, freq, width;
        juce::ToggleButton on { "ON" };
        juce::ComboBox style, route, shape;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> onAtt;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> styleAtt, routeAtt, shapeAtt;
        juce::Rectangle<int> area;
    };
    void setupKnob (Knob&, const char* name, const char* tip, const juce::String& paramId);

    ToneEqProcessor& proc;
    xazaui::LookAndFeel lnf;
    juce::TooltipWindow tooltips { this, 600 };
    juce::Component content;   // laid out at the design size, scaled as a whole
    CurveView curve { proc };
    std::array<Column, xaza::tne::numBands> cols;
    Knob output;
    juce::ToggleButton autoGain { "AUTO GAIN" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> autoGainAtt;
    juce::ComboBox presets;
    juce::Rectangle<int> sideArea;
    float inPeak = -120.0f, outPk = -120.0f;

    static constexpr int designW = 960, designH = 560;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ToneEqEditor)
};
