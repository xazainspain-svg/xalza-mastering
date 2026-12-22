// XAZA PARALLEL DYN EQ - editor. XAZAINSPAIN visual identity: graphite, matte surfaces, technological green.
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


/** EQ curve with draggable band nodes (drag: frequency / gain, wheel: Q, double-click: new band).
    Dim line = static curve, bright line = curve with the current dynamic gains. */
class CurveView : public juce::Component
{
public:
    explicit CurveView (ParallelDynEqProcessor& p) : proc (p) {}
    std::function<void (int)> onSelect;
    int selected = 0;
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    juce::Rectangle<float> plot() const { return getLocalBounds().toFloat().reduced (30.0f, 14.0f).withTrimmedBottom (6.0f); }
    float freqToX (double f) const;
    double xToFreq (float x) const;
    float dbToY (double db) const;
    double yToDb (float y) const;
    static constexpr double fLo = 10.0, fHi = 30000.0, dbRange = 24.0;

private:
    int hitBand (juce::Point<float>) const;
    void setParam (const juce::String& id, float value);
    ParallelDynEqProcessor& proc;
    int dragging = -1;
};

class ParallelDynEqEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit ParallelDynEqEditor (ParallelDynEqProcessor&);
    ~ParallelDynEqEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void selectBand (int band);

    struct Knob
    {
        juce::Slider slider { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow };
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };
    void setupKnob (Knob&, const char* name, const char* tip);

    ParallelDynEqProcessor& proc;
    xazaui::LookAndFeel lnf;
    juce::TooltipWindow tooltips { this, 600 };
    juce::Component content;   // laid out at the design size, scaled as a whole
    CurveView curve { proc };
    Knob freq, gain, q, thr, ratio, range, att, rel, output, cThr, cRatio, cAtt, cRel, cMakeup;
    juce::ToggleButton bandOn { "ON" }, dynOn { "DYNAMIC" }, scOn { "EXT SC" }, soloOn { "SOLO" }, compOn { "COMP ON" };
    juce::ComboBox type, slope, route, presets;
    std::array<juce::TextButton, xaza::pde::numBands> bandButtons;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> onAtt, dynAtt, scAtt, soloAtt, compOnAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> typeAtt, slopeAtt, routeAtt;
    juce::Rectangle<int> sideArea, stripArea, compArea, grArea;
    float compGr = 0.0f;
    float inPeak = -120.0f, outPk = -120.0f;
    int selected = 0;

    static constexpr int designW = 1150, designH = 520;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ParallelDynEqEditor)
};
