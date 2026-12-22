// XAZA VOCAL MATCHER - editor. XAZAINSPAIN visual identity: graphite, matte surfaces, technological green.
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


/** Timeline of the captured take: guide envelope (grey), dub before (amber) and after alignment (green), and the
    offset applied to the dub (ms). Wheel / Shift+wheel / drag: scroll; Ctrl/Cmd+wheel: zoom. */
class AlignView : public juce::Component
{
public:
    explicit AlignView (VocalMatcherProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void fitToTake();
    void followPlayhead (double seconds);
    bool follow = true;

private:
    juce::Rectangle<float> plotArea() const { return getLocalBounds().toFloat().reduced (12.0f, 8.0f).withTrimmedTop (20.0f).withTrimmedLeft (44.0f).withTrimmedBottom (14.0f); }
    float xOf (double seconds) const;
    double secondsAt (float x) const;

    VocalMatcherProcessor& proc;
    double viewStart = 0.0, viewSeconds = 10.0, panStart = 0.0;
};

class VocalMatcherEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit VocalMatcherEditor (VocalMatcherProcessor&);
    ~VocalMatcherEditor() override;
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

    VocalMatcherProcessor& proc;
    xazaui::LookAndFeel lnf;
    juce::TooltipWindow tooltips { this, 600 };
    juce::Component content;
    AlignView view { proc };
    Knob amount, pitchK, detailK, levelK, smoothing, output;
    juce::ComboBox maxShift;
    juce::Label maxShiftLabel;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> maxShiftAtt;
    juce::ToggleButton captureB { "CAPTURE" }, follow { "FOLLOW" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> captureAtt;
    juce::TextButton realign { "RE-ALIGN" }, clearTake { "CLEAR TAKE" }, fit { "FIT" };
    juce::ComboBox presets;
    juce::Rectangle<int> alignArea, outArea, takeArea, infoArea;

    static constexpr int designW = 1240, designH = 720;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VocalMatcherEditor)
};
