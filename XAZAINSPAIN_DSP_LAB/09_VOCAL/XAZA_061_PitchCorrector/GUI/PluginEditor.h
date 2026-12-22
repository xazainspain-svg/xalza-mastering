// XAZA PITCH CORRECTOR - editor. Its face is described in Identity.h and drawn by the shared XAZA skin kit.
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "XazaSkin.h"
#include <array>

/** Pitch history on a piano roll: sung pitch, corrected pitch and the target notes as blocks. */
class PitchView : public juce::Component
{
public:
    explicit PitchView (PitchCorrectorProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void push (const xaza::ptc::DisplayFrame& f);
    xaza::ptc::DisplayFrame last;

private:
    static constexpr int histLen = 1600;   // 4 s at 400 frames/s
    std::array<xaza::ptc::DisplayFrame, histLen> hist {};
    int pos = 0;
    float centre = 62.0f, span = 16.0f;
    PitchCorrectorProcessor& proc;
};

/** Chromatic circle: the 12 notes (lit = in the scale; click to add or remove one), a hand for the sung pitch,
    a dot for the corrected one, and the note with its deviation in the middle. */
class NoteWheel : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit NoteWheel (PitchCorrectorProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void show (const xaza::ptc::DisplayFrame& f) { frame = f; repaint(); }

private:
    float radius() const { return 0.5f * (float) juce::jmin (getWidth(), getHeight()) - 4.0f; }
    PitchCorrectorProcessor& proc;
    xaza::ptc::DisplayFrame frame;
};

class PitchCorrectorEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit PitchCorrectorEditor (PitchCorrectorProcessor&);
    ~PitchCorrectorEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    enum Page { harmonyPage, vibratoPage, voicePage, setupPage, numPages };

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
    void setPage (int);
    void updateKeyButton();
    void setParam (const juce::String& id, float value);

    PitchCorrectorProcessor& proc;
    xazaui::LookAndFeel lnf;
    juce::TooltipWindow tooltips { this, 600 };
    juce::Component content;
    PitchView view { proc };
    NoteWheel wheel { proc };
    Knob retune, humanize, flex, tracking, a4, natVib, vibRate, vibDepth, vibDelay, vibOnset, transpose, fine, formant, throat, mix, output;
    Choice inputType, key, scale, midiMode, vibShape;
    struct HarmonyRow { Choice interval; Knob level, pan; };
    std::array<HarmonyRow, xaza::ptc::maxHarmonies> harmony;
    juce::Label harmonyHint;
    Toggle hard, classic, formantLock, live;
    juce::TextButton useKey;
    std::array<juce::TextButton, numPages> tabs;
    juce::ComboBox presets;
    juce::Label latency;
    juce::Rectangle<int> songArea, tuneArea, pageArea, outArea;
    int page = harmonyPage;

    static constexpr int designW = 1240, designH = 720;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PitchCorrectorEditor)
};
