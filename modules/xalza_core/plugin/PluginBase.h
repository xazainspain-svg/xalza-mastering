#pragma once

namespace xalza
{
/** What the generic MX-2026 editor shows for a plugin. Each group becomes an engraved panel;
    float parameters become knobs, choice parameters selectors, bool parameters latching buttons. */
struct EditorSpec
{
    struct Group { juce::String name; juce::StringArray params; };
    juce::String product, subtitle;
    std::vector<Group> groups;
    bool showGainReduction = false;
    int defaultVisualMode = VisualEngine::psychedelicFlow;
};

/** Common base for every XAZA plugin: parameter state, visual taps, output metering
    (true peak + loudness), gain-reduction reporting, state save/restore and the generic editor.
    Subclasses implement prepareDsp() and processDsp() only. */
class PluginBase : public juce::AudioProcessor
{
public:
    explicit PluginBase (juce::AudioProcessorValueTreeState::ParameterLayout layout);

    // DSP hooks ---------------------------------------------------------------------------------
    virtual void prepareDsp (double sampleRate, int maxBlock, int numChannels) = 0;
    virtual void processDsp (juce::AudioBuffer<float>&) = 0;
    virtual EditorSpec editorSpec() const = 0;
    /** Optional: EQ curve / nodes for the interactive Equalizer mode. */
    virtual void addVisualHooks (VisualSources&) {}
    /** Optional: an extra custom panel (e.g. the reference agent) shown with the parameter panels.
        Set name and weight (width in knob units). */
    virtual std::unique_ptr<juce::Component> createExtraPanel (juce::String& /*name*/, int& /*weight*/) { return {}; }

    // shared state ------------------------------------------------------------------------------
    juce::AudioProcessorValueTreeState state;
    AudioTap inputTap, outputTap;
    TruePeakMeter outputMeter;
    LoudnessMeter outputLoudness;
    juce::ValueTree visualState() { return state.state.getOrCreateChildWithName ("VISUAL", nullptr); }

    float param (const juce::String& id) const noexcept     { return state.getRawParameterValue (id)->load(); }
    bool flag (const juce::String& id) const noexcept       { return param (id) > 0.5f; }
    int choice (const juce::String& id) const noexcept      { return (int) param (id); }
    /** Audio thread: report the gain reduction of this block (dB <= 0). */
    void reportGainReduction (float db) noexcept            { if (db < grDb.load()) grDb = db; }
    /** UI: deepest reduction since the last call. */
    float popGainReduction() noexcept                       { return grDb.exchange (0.0f); }
    float getInputPeakDb() const noexcept                   { return juce::Decibels::gainToDecibels (inputPeak.load(), -100.0f); }

    // AudioProcessor ----------------------------------------------------------------------------
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override                        { return true; }
   #ifdef JucePlugin_Name
    const juce::String getName() const override            { return JucePlugin_Name; }
   #else
    const juce::String getName() const override            { return "XAZA"; }
   #endif
    bool acceptsMidi() const override                      { return false; }
    bool producesMidi() const override                     { return false; }
    double getTailLengthSeconds() const override           { return 0.0; }
    int getNumPrograms() override                          { return 1; }
    int getCurrentProgram() override                       { return 0; }
    void setCurrentProgram (int) override                  {}
    const juce::String getProgramName (int) override       { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // parameter helpers for subclasses' layouts -------------------------------------------------
    static std::unique_ptr<juce::AudioParameterFloat> floatParam (const juce::String& id, const juce::String& name,
                                                                  float min, float max, float def, const juce::String& unit,
                                                                  int decimals = 1, float skewCentre = 0.0f);
    static std::unique_ptr<juce::AudioParameterChoice> choiceParam (const juce::String& id, const juce::String& name,
                                                                    const juce::StringArray& choices, int def);
    static std::unique_ptr<juce::AudioParameterBool> boolParam (const juce::String& id, const juce::String& name, bool def);

private:
    std::atomic<float> grDb { 0.0f }, inputPeak { 0.0f };
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PluginBase)
};

/** The shared MX-2026 editor: chassis, visual deck, level column and the parameter panels. */
class GenericEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit GenericEditor (PluginBase&);
    ~GenericEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;

    struct Panel { juce::String name; juce::Rectangle<int> bounds; std::vector<juce::Component*> items; int weight = 0; bool custom = false; };
    std::unique_ptr<juce::Component> extraPanel;

    PluginBase& processor;
    EditorSpec spec;
    XalzaLookAndFeel lnf;
    VisualDeck deck;
    juce::OwnedArray<Knob> knobs;
    juce::OwnedArray<juce::ComboBox> combos;
    juce::OwnedArray<HardButton> buttons;
    juce::OwnedArray<juce::AudioProcessorValueTreeState::ComboBoxAttachment> comboAttachments;
    juce::OwnedArray<juce::AudioProcessorValueTreeState::ButtonAttachment> buttonAttachments;
    std::map<juce::Component*, juce::String> captions;
    std::vector<Panel> panels;
    LevelBar inBar { -60.0f, 0.0f }, outBar { -60.0f, 0.0f }, grBar { -24.0f, 0.0f, true };
    juce::Rectangle<int> meterColumn;
    float grHold = 0.0f;
    int panelRows = 1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GenericEditor)
};
} // namespace xalza
