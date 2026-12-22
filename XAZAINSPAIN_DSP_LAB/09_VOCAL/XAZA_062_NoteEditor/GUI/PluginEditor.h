// XAZA NOTE EDITOR - editor. XAZAINSPAIN visual identity: graphite, matte surfaces, technological green.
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


/** Piano roll of the captured take: notes as blobs at their final pitch, original (dim) and edited (green) pitch curves.
    Click selects (Shift adds), vertical drag moves the selected notes (semitone steps; Alt = free), double click resets a note.
    Wheel: pitch; Shift+wheel or drag on empty space: time; Ctrl/Cmd+wheel: zoom. */
class NoteView : public juce::Component
{
public:
    explicit NoteView (NoteEditorProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void fitToTake();
    void followPlayhead (double seconds);
    bool follow = true;

private:
    juce::Rectangle<float> plotArea() const { return getLocalBounds().toFloat().reduced (12.0f, 8.0f).withTrimmedTop (20.0f).withTrimmedLeft (36.0f).withTrimmedBottom (14.0f); }
    float xOf (double seconds) const;
    double secondsAt (float x) const;
    float yOf (float midi) const;
    float midiAt (float y) const;
    int noteAt (juce::Point<float>) const;

    NoteEditorProcessor& proc;
    double viewStart = 0.0, viewSeconds = 8.0;
    float centre = 62.0f, semisVisible = 18.0f;
    int dragNote = -1;
    float dragStartY = 0.0f;
    std::vector<float> dragStartShift;
    double panStart = 0.0;
    bool panning = false;
};

class NoteEditorEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit NoteEditorEditor (NoteEditorProcessor&);
    ~NoteEditorEditor() override;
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
    void editSelected (std::function<void (xaza::ned::Note&)>);

    NoteEditorProcessor& proc;
    xazaui::LookAndFeel lnf;
    juce::TooltipWindow tooltips { this, 600 };
    juce::Component content;
    NoteView view { proc };
    Knob centreK, driftK, formant, throat, mix, output;
    juce::ComboBox inputType;
    juce::Label inputTypeLabel;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> inputTypeAtt;
    juce::ToggleButton record { "RECORD" }, formantLock { "FORMANT LOCK" }, follow { "FOLLOW" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> recordAtt, formantLockAtt;
    juce::TextButton snap { "SNAP SELECTED" }, resetSel { "RESET SELECTED" }, selectAll { "SELECT ALL" }, redetect { "RE-DETECT" }, clearTake { "CLEAR TAKE" }, fit { "FIT" };
    juce::ComboBox presets;
    juce::Rectangle<int> corrArea, voiceArea, takeArea, infoArea;

    static constexpr int designW = 1240, designH = 720;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NoteEditorEditor)
};
