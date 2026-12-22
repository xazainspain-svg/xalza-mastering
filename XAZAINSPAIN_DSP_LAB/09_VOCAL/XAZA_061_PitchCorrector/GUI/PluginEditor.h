// XAZA PITCH CORRECTOR - editor. XAZAINSPAIN visual identity: graphite, matte surfaces, technological green.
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


/** Pitch history: input (dim), corrected output (green) and target notes, scrolling, with the scale notes shaded. */
class PitchView : public juce::Component
{
public:
    explicit PitchView (PitchCorrectorProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void push (const xaza::ptc::DisplayFrame& f) { hist[(size_t) pos] = f; pos = (pos + 1) % histLen; last = f; }
    xaza::ptc::DisplayFrame last;

private:
    static constexpr int histLen = 1600;   // 4 s at 400 frames/s
    std::array<xaza::ptc::DisplayFrame, histLen> hist {};
    int pos = 0;
    float centre = 64.0f;
    PitchCorrectorProcessor& proc;
};

/** 12 note buttons: shows the active scale; a click edits the note and switches the scale to Custom. */
class NoteStrip : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit NoteStrip (PitchCorrectorProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    int current = -1;

private:
    PitchCorrectorProcessor& proc;
};

class PitchCorrectorEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit PitchCorrectorEditor (PitchCorrectorProcessor&);
    ~PitchCorrectorEditor() override;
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
    struct Toggle
    {
        juce::ToggleButton button;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> attachment;
    };
    void setupKnob (Knob&, const char* name, const char* tip, const juce::String& paramId, juce::Colour c);
    void setupChoice (Choice&, const char* name, const char* tip, const juce::String& paramId);
    void setupToggle (Toggle&, const char* name, const char* tip, const juce::String& paramId);

    PitchCorrectorProcessor& proc;
    xazaui::LookAndFeel lnf;
    juce::TooltipWindow tooltips { this, 600 };
    juce::Component content;
    PitchView view { proc };
    NoteStrip notes { proc };
    Knob retune, humanize, flex, tracking, a4, natVib, vibRate, vibDepth, vibDelay, vibOnset, transpose, fine, formant, throat, mix, output;
    Choice inputType, key, scale, midiMode, vibShape;
    Toggle hard, formantLock;
    juce::ComboBox presets;
    juce::Rectangle<int> tuneArea, corrArea, vibArea, pitchArea, outArea, readArea;

    static constexpr int designW = 1240, designH = 720;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PitchCorrectorEditor)
};
