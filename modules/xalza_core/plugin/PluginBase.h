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
    juce::String engine = "Mastering Engine MX-2026";   // header line after the subtitle
};

/** Common base for every XAZA plugin: parameter state, visual taps, output metering
    (true peak + loudness), gain-reduction reporting, state save/restore and the generic editor.
    Subclasses implement prepareDsp() and processDsp() only. */
class PluginBase : public juce::AudioProcessor
{
public:
    /** withAutoGain adds the "autoGain" switch: the plugin then compensates the level its own
        processing adds or removes (user gains "output"/"makeup" pass through untouched).
        Every plugin except the limiter and the maximizer uses it. */
    explicit PluginBase (juce::AudioProcessorValueTreeState::ParameterLayout layout, bool withAutoGain = true);
    /** Options for the mixing plugins: an optional external sidechain input bus (off until the host
        routes it) and the auto gain switch's default. */
    struct Options { bool autoGain = true, autoGainDefault = true, sidechain = false; };
    PluginBase (juce::AudioProcessorValueTreeState::ParameterLayout layout, Options options);
    ~PluginBase() override;

    /** processDsp() is called in sub-blocks of at most this many samples; float parameters are
        smoothed (20 ms) between sub-blocks, so coefficient changes are tiny steps and gains can be
        ramped per sample with applyGainRamp(). */
    static constexpr int subBlockSize = 32;

    // DSP hooks ---------------------------------------------------------------------------------
    virtual void prepareDsp (double sampleRate, int maxBlock, int numChannels) = 0;
    virtual void processDsp (juce::AudioBuffer<float>&) = 0;
    virtual EditorSpec editorSpec() const = 0;
    /** editorSpec() plus the auto gain switch in the last panel when the plugin has one. */
    EditorSpec editorSpecWithAutoGain() const
    {
        auto s = editorSpec();
        if (hasAutoGain && ! s.groups.empty())
        {
            bool listed = false;
            for (auto& g : s.groups) listed = listed || g.params.contains ("autoGain");
            if (! listed) s.groups.back().params.add ("autoGain");
        }
        return s;
    }
    /** Optional: EQ curve / nodes for the interactive Equalizer mode. */
    virtual void addVisualHooks (VisualSources&) {}
    /** Optional: an extra custom panel (e.g. the reference agent) shown with the parameter panels.
        Set name and weight (width in knob units). */
    virtual std::unique_ptr<juce::Component> createExtraPanel (juce::String& /*name*/, int& /*weight*/) { return {}; }
    /** Optional: plugin-specific actions Claude can run through the Claude Link (e.g. the reference
        agent). Called on the message thread; return a result object, or an object with "error". */
    /** Factory preset: name and plain parameter values; parameters not listed go to their defaults. */
    struct Preset { juce::String name; std::vector<std::pair<juce::String, float>> values; };
    virtual std::vector<Preset> factoryPresets() const { return {}; }
    /** Applies a factory preset (0 = default settings). Message thread. */
    void loadFactoryPreset (int index);

    virtual juce::StringArray linkActions() const { return {}; }
    virtual juce::var runLinkAction (const juce::String& /*name*/, const juce::var& /*args*/) { return {}; }
    /** Auto gain, deterministic: return true and the compensation in dB when it can be derived from the
        parameters (EQ curves, compressor curves, shaper drive). Program-independent, so measurement
        tools see a constant offset. Otherwise the K-weighted in/out loudness is matched (1.5 s window, 0.3 s glide). */
    virtual bool staticAutoGainDb (float& /*db*/) { return false; }
    /** Auto gain holds (unity) while this is true: default = "delta" or "listen" engaged. */
    virtual bool autoGainBypassed() const;

    // shared state ------------------------------------------------------------------------------
    juce::AudioProcessorValueTreeState state;
    AudioTap inputTap, outputTap;
    TruePeakMeter outputMeter;
    LoudnessMeter outputLoudness;
    juce::ValueTree visualState() { return state.state.getOrCreateChildWithName ("VISUAL", nullptr); }

    /** Parameter value without allocation (sorted id cache). Float parameters return the smoothed
        value at the end of the current sub-block; choices and switches the raw value. */
    float param (const char* id) const noexcept             { const auto* e = find (id); return e ? e->cur.load (std::memory_order_relaxed) : 0.0f; }
    float param (const juce::String& id) const noexcept     { return param (id.toRawUTF8()); }
    /** Smoothed value at the start of the current sub-block (for per-sample ramps). */
    float paramStart (const char* id) const noexcept        { const auto* e = find (id); return e ? e->prev.load (std::memory_order_relaxed) : 0.0f; }
    bool flag (const char* id) const noexcept               { return param (id) > 0.5f; }
    bool flag (const juce::String& id) const noexcept       { return param (id) > 0.5f; }
    int choice (const char* id) const noexcept              { return (int) param (id); }
    int choice (const juce::String& id) const noexcept      { return (int) param (id); }
    bool hasParam (const char* id) const noexcept           { return find (id) != nullptr; }
    /** id built from a prefix and an index ("gain" 2 -> "gain2") on the stack, no allocation. */
    static const char* indexedId (char (&buf)[32], const char* prefix, int index) noexcept
    {
        std::snprintf (buf, sizeof (buf), "%s%d", prefix, index);
        return buf;
    }
    float param (const char* prefix, int index) const noexcept { char b[32]; return param (indexedId (b, prefix, index)); }
    bool flag (const char* prefix, int index) const noexcept   { return param (prefix, index) > 0.5f; }
    int choice (const char* prefix, int index) const noexcept  { return (int) param (prefix, index); }
    /** Multiply the sub-block by a dB parameter, ramped per sample from the previous sub-block's value. */
    void applyGainRamp (juce::AudioBuffer<float>& buffer, const char* dbParamId) const noexcept
    {
        const auto a = juce::Decibels::decibelsToGain (paramStart (dbParamId), -200.0f);
        const auto b = juce::Decibels::decibelsToGain (param (dbParamId), -200.0f);
        if (a == b) buffer.applyGain (b);
        else        buffer.applyGainRamp (0, buffer.getNumSamples(), a, b);
    }
    float getAutoGainDb() const noexcept                    { return autoGainDbNow.load(); }
    /** External sidechain of the current sub-block (same samples as processDsp's buffer); no channels
        when the plugin has no sidechain bus or the host has not connected it. */
    const juce::AudioBuffer<float>& sidechain() const noexcept { return scActive ? scSub : scNone; }
    bool hasSidechainSignal() const noexcept                { return scActive; }
    /** Host transport at the start of the current sub-block (tempo always valid: 120 if unknown). */
    struct Transport { double bpm = 120.0, ppq = 0.0; bool playing = false, hasPpq = false; };
    const Transport& transport() const noexcept             { return transportNow; }
    /** Audio thread: report the gain reduction of this block (dB <= 0). */
    void reportGainReduction (float db) noexcept
    {
        if (db < grDb.load()) grDb = db;
        if (db < linkGrDb.load()) linkGrDb = db;
    }
    /** UI: deepest reduction since the last call. */
    float popGainReduction() noexcept                       { return grDb.exchange (0.0f); }
    float getInputPeakDb() const noexcept                   { return juce::Decibels::gainToDecibels (inputPeak.load(), -100.0f); }

    // AudioProcessor ----------------------------------------------------------------------------
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorParameter* getBypassParameter() const override { return state.getParameter ("bypass"); }
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override                        { return true; }
   #ifdef JucePlugin_Name
    const juce::String getName() const override            { return JucePlugin_Name; }
   #else
    const juce::String getName() const override            { return "XAZA"; }
   #endif
    bool acceptsMidi() const override                      { return false; }
    bool producesMidi() const override                     { return false; }
    double getTailLengthSeconds() const override           { return tailSeconds; }
    // factory presets live in the plugin's own selector (not host programs: a VST3 program
    // parameter restored by the host would re-apply a preset over the saved state)
    int getNumPrograms() override                          { return 1; }
    int getCurrentProgram() override                       { return 0; }
    void setCurrentProgram (int) override                  {}
    const juce::String getProgramName (int) override       { return {}; }
    int getNumFactoryPresets() const                       { return 1 + (int) presetCache().size(); }
    int getCurrentFactoryPreset() const noexcept           { return currentPreset; }
    juce::String getFactoryPresetName (int index) const
    {
        const auto& p = presetCache();
        return index == 0 ? juce::String ("Default") : (index > 0 && index <= (int) p.size() ? p[(size_t) index - 1].name : juce::String());
    }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;
    void updateTrackProperties (const TrackProperties&) override;

    /** Delay / reverb tails: how long the plugin rings after the input stops. */
    void setTailSeconds (double s) noexcept                { tailSeconds = s; }

    // parameter helpers for subclasses' layouts -------------------------------------------------
    static std::unique_ptr<juce::AudioParameterFloat> floatParam (const juce::String& id, const juce::String& name,
                                                                  float min, float max, float def, const juce::String& unit,
                                                                  int decimals = 1, float skewCentre = 0.0f);
    static std::unique_ptr<juce::AudioParameterChoice> choiceParam (const juce::String& id, const juce::String& name,
                                                                    const juce::StringArray& choices, int def);
    static std::unique_ptr<juce::AudioParameterBool> boolParam (const juce::String& id, const juce::String& name, bool def);

private:
    struct ParamEntry
    {
        std::string id;
        std::atomic<float>* raw = nullptr;
        bool smooth = false;
        float range = 1.0f;
        std::atomic<float> cur { 0.0f }, prev { 0.0f };
    };
    std::vector<std::unique_ptr<ParamEntry>> params;   // sorted by id
    juce::AudioBuffer<float> scSub, scNone;    // sidechain view of the current sub-block / no sidechain
    bool scActive = false;
    Transport transportNow;
    bool withSidechainBus = false;
    const std::vector<Preset>& presetCache() const
    {
        if (! presetsBuilt) { presets = factoryPresets(); presetsBuilt = true; }
        return presets;
    }
    mutable std::vector<Preset> presets;
    mutable bool presetsBuilt = false;
    int currentPreset = 0;
    const ParamEntry* find (const char* id) const noexcept;
    static BusesProperties busesFor (bool sidechain);
    void advanceParams (int numSamples, bool snap) noexcept;
    void runAutoGain (juce::AudioBuffer<float>& in, juce::AudioBuffer<float>& out, bool beforeDsp) noexcept;

    std::atomic<float> grDb { 0.0f }, inputPeak { 0.0f }, autoGainDbNow { 0.0f }, linkGrDb { 0.0f };
    std::atomic<bool> linkMeterReset { false };
    HostBypass hostBypass;
    bool forceBypass = false;
    AudioTap linkTap;                          // Claude Link analysis, filled only while the link listens
    double fs = 48000.0, tailSeconds = 0.0;
    float smoothCoeff = 0.1f;
    bool snapParams = true, hasAutoGain = false;
    // auto gain state
    Biquad kShelfIn, kHpIn, kShelfOut, kHpOut;
    double energyIn = 0.0, energyOut = 0.0, meanIn = 0.0, meanOut = 0.0;
    std::vector<double> inHistory;   // input energy per sub-block, read back latency-aligned
    int inHistoryPos = 0, subBlocksSeen = 0, agLearned = 0, gridPhase = 0;   // gridPhase: position in the 32-sample grid
    double cellEnergyIn = 0.0, cellEnergyOut = 0.0;
    float agGain = 1.0f, agPrevGain = 1.0f;
    bool agPrimed = false;
    std::unique_ptr<ClaudeBridge> claudeLink;  // last member: stopped first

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
    juce::ComboBox presetBox;   // factory presets (own selector, not host programs)
    HardButton gpuButton { "GPU", true };
    juce::OwnedArray<HardButton> buttons;
    juce::OwnedArray<juce::AudioProcessorValueTreeState::ComboBoxAttachment> comboAttachments;
    juce::OwnedArray<juce::AudioProcessorValueTreeState::ButtonAttachment> buttonAttachments;
    std::map<juce::Component*, juce::String> captions;
    std::vector<Panel> panels;
    LevelBar inBar { -60.0f, 0.0f }, outBar { -60.0f, 0.0f }, grBar { -24.0f, 0.0f, true };
    juce::Rectangle<int> meterColumn;
    float grHold = 0.0f;
    int panelRows = 1;
    EditorScaler scaler;
    GpuRenderer gpu;   // last: detached first

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GenericEditor)
};
} // namespace xalza
