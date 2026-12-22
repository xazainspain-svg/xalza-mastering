// XAZA NOTE EDITOR - editor. Its face is described in Identity.h and drawn by the shared XAZA skin kit.
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "Visualizer.h"
#include <array>



/** Piano roll of the captured take: notes as blobs at their final pitch, original and edited pitch curves. Rows of the scale are lit and
    doubtful notes are outlined. Click selects (Shift adds), vertical drag moves the selected notes (semitone steps; Alt = free),
    double click resets a note, right click opens its menu.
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
    /** Selects the next doubtful note after the current one, shows it and marks it as listened to. */
    void nextToCheck();
    bool follow = true;

private:
    juce::Rectangle<float> plotArea() const { return getLocalBounds().toFloat().reduced (12.0f, 8.0f).withTrimmedTop (20.0f).withTrimmedLeft (36.0f).withTrimmedBottom (38.0f); }
    float xOf (double seconds) const;
    double secondsAt (float x) const;
    float yOf (float midi) const;
    float midiAt (float y) const;
    int noteAt (juce::Point<float>) const;
    void showNoteMenu (int note, int frame);
    juce::String status() const;

    NoteEditorProcessor& proc;
    double viewStart = 0.0, viewSeconds = 8.0;
    float centre = 62.0f, semisVisible = 18.0f;
    int dragNote = -1;
    float dragStartY = 0.0f;
    std::vector<float> dragStartShift;
    double panStart = 0.0;
    bool panning = false, edited = false;
};

/** Drag it onto a track of the host to get the melody as MIDI; click it to save the file. */
class MidiTile : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit MidiTile (NoteEditorProcessor& p) : proc (p) { setMouseCursor (juce::MouseCursor::DraggingHandCursor); }
    void paint (juce::Graphics&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    juce::File writeTemporary() const;
    NoteEditorProcessor& proc;
    bool dragging = false;
    std::unique_ptr<juce::FileChooser> chooser;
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
    xazaui::Visualizer<NoteEditorProcessor, xazaui::Scene> visual { proc, xazaui::stage };
    NoteView view { proc };
    MidiTile midi { proc };
    Knob centreK, driftK, vibratoK, formant, throat, mix, output;
    struct Choice
    {
        juce::ComboBox box;
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> attachment;
    };
    void setupChoice (Choice&, const char* name, const char* tip, const juce::String& paramId);
    Choice key, scale, inputType;
    juce::ToggleButton record { "RECORD" }, formantLock { "FORMANT LOCK" }, follow { "FOLLOW" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> recordAtt, formantLockAtt;
    juce::TextButton fixTake { "FIX TAKE" }, check, undo { "UNDO" }, redo { "REDO" }, snap { "SNAP" }, resetSel { "RESET" }, split { "CUT" }, join { "JOIN" },
                     selectAll { "SELECT ALL" }, redetect { "RE-DETECT" }, clearTake { "CLEAR TAKE" }, fit { "FIT" };
    juce::ComboBox presets;
    juce::Rectangle<int> songArea, corrArea, notesArea, voiceArea, midiArea;

    static constexpr int designW = 1240, designH = 720;
    static constexpr int fullW = designW + xazaui::stage.addW(), fullH = designH + xazaui::stage.addH();   // with the room of the live scene
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NoteEditorEditor)
};
