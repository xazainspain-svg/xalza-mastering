#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;
namespace tn = xaza::ptc;

const StringArray& PitchCorrectorProcessor::noteNames()
{
    static const StringArray n { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    return n;
}

AudioProcessorValueTreeState::ParameterLayout PitchCorrectorProcessor::createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout l;
    auto num = [] (const String& id, const String& name, NormalisableRange<float> r, float def, const String& unit, int decimals)
    {
        return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def,
                   AudioParameterFloatAttributes().withLabel (unit)
                       .withStringFromValueFunction ([unit, decimals] (float v, int) { return String (v, decimals) + (unit.isEmpty() ? "" : " " + unit); }));
    };
    auto skewed = [] (float lo, float hi, float interval, float centre) { NormalisableRange<float> r (lo, hi, interval); r.setSkewForCentre (centre); return r; };
    auto choice = [] (const String& id, const String& name, const StringArray& items, int def)
    { return std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, items, def); };
    auto flag = [] (const String& id, const String& name, bool def) { return std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def); };

    StringArray types, scales;
    for (const auto& t : tn::inputTypes) types.add (t.name);
    for (const auto* s : tn::scaleNames()) scales.add (s);
    l.add (choice ("inputType", "Input Type", types, 1));
    l.add (choice ("key", "Key", noteNames(), 0));
    l.add (choice ("scale", "Scale", scales, 0));
    l.add (choice ("midiMode", "MIDI Target", { "Off", "Target Notes", "Target Exact" }, 0));
    l.add (num ("a4", "Reference A4", NormalisableRange<float> (415.0f, 466.0f, 0.1f), 440.0f, "Hz", 1));
    l.add (num ("retune", "Retune Speed", skewed (0.0f, 400.0f, 0.1f, 40.0f), 20.0f, "ms", 0));
    l.add (num ("humanize", "Humanize", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 0.0f, "%", 0));
    l.add (num ("flex", "Flex", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 0.0f, "%", 0));
    l.add (num ("tracking", "Tracking", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 50.0f, "%", 0));
    l.add (flag ("hard", "Hard Tune", false));
    l.add (num ("natVib", "Natural Vibrato", NormalisableRange<float> (0.0f, 300.0f, 0.1f), 100.0f, "%", 0));
    l.add (choice ("vibShape", "Vibrato Shape", { "Sine", "Triangle", "Square", "Saw" }, 0));
    l.add (num ("vibRate", "Vibrato Rate", skewed (0.5f, 10.0f, 0.01f, 4.0f), 5.5f, "Hz", 2));
    l.add (num ("vibDepth", "Vibrato Depth", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 0.0f, "ct", 0));
    l.add (num ("vibDelay", "Vibrato Delay", skewed (0.0f, 2000.0f, 1.0f, 400.0f), 300.0f, "ms", 0));
    l.add (num ("vibOnset", "Vibrato Onset", skewed (0.0f, 2000.0f, 1.0f, 400.0f), 400.0f, "ms", 0));
    l.add (num ("transpose", "Transpose", NormalisableRange<float> (-24.0f, 24.0f, 1.0f), 0.0f, "st", 0));
    l.add (num ("fine", "Fine", NormalisableRange<float> (-100.0f, 100.0f, 0.1f), 0.0f, "ct", 0));
    l.add (num ("formant", "Formant", NormalisableRange<float> (-12.0f, 12.0f, 0.01f), 0.0f, "st", 1));
    l.add (num ("throat", "Throat", NormalisableRange<float> (50.0f, 180.0f, 0.1f), 100.0f, "%", 0));
    l.add (flag ("formantPreserve", "Formant Lock", true));
    l.add (num ("mix", "Mix", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f, "%", 0));
    l.add (num ("output", "Output", NormalisableRange<float> (-18.0f, 12.0f, 0.01f), 0.0f, "dB", 1));
    for (int i = 0; i < 12; ++i) l.add (flag ("n" + String (i), "Note " + noteNames()[i], true));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "live", 2 }, "Live Mode", false));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "classic", 4 }, "Classic", false));
    l.add (flag ("bypass", "Bypass", false));
    StringArray intervals;
    for (const auto& h : tn::harmonyIntervals) intervals.add (h.name);
    for (int k = 1; k <= tn::maxHarmonies; ++k)
    {
        const String id = "h" + String (k), name = "Harmony " + String (k);
        const float side = k == 1 ? -60.0f : 60.0f;
        l.add (std::make_unique<AudioParameterChoice> (ParameterID { id + "Interval", 3 }, name + " Interval", intervals, 0));
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { id + "Level", 3 }, name + " Level", NormalisableRange<float> (-30.0f, 6.0f, 0.1f), -6.0f,
                   AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction ([] (float v, int) { return String (v, 1) + " dB"; })));
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { id + "Pan", 3 }, name + " Pan", NormalisableRange<float> (-100.0f, 100.0f, 1.0f), side,
                   AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { const int p = roundToInt (v); return p == 0 ? String ("C") : String (std::abs (p)) + (p < 0 ? " L" : " R"); })));
    }
    return l;
}

PitchCorrectorProcessor::PitchCorrectorProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "XazaPitchCorrector", createLayout())
{
    bypassParam = dynamic_cast<AudioParameterBool*> (state.getParameter ("bypass"));
    for (int k = 0; k < tn::maxHarmonies; ++k)
        for (int j = 0; j < 3; ++j)
            harmonyParams[(size_t) k][(size_t) j] = state.getRawParameterValue ("h" + String (k + 1) + (j == 0 ? "Interval" : j == 1 ? "Level" : "Pan"));
    for (int i = 0; i < 12; ++i) noteParams[(size_t) i] = state.getRawParameterValue ("n" + String (i));
}

bool PitchCorrectorProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo()) return false;
    return layouts.getMainInputChannelSet() == out;
}

uint16_t PitchCorrectorProcessor::currentMask() const
{
    uint16_t mask = 0;
    for (int i = 0; i < 12; ++i)
        if (noteParams[(size_t) i]->load() > 0.5f) mask |= (uint16_t) (1u << i);
    auto v = [this] (const char* id) { return (int) state.getRawParameterValue (id)->load(); };
    return tn::scaleMaskAbsolute (v ("scale"), v ("key"), mask);
}

void PitchCorrectorProcessor::readSettings()
{
    auto v = [this] (const char* id) { return state.getRawParameterValue (id)->load(); };
    auto& s = engine.settings;
    s.liveMode = v ("live") > 0.5f;
    s.inputType = (int) v ("inputType"); s.key = (int) v ("key"); s.scale = (int) v ("scale"); s.midiMode = (int) v ("midiMode");
    s.a4 = v ("a4"); s.retuneMs = v ("retune"); s.humanize = v ("humanize") * 0.01f; s.flex = v ("flex") * 0.01f;
    s.tracking = v ("tracking") * 0.01f; s.hardTune = v ("hard") > 0.5f; s.classic = v ("classic") > 0.5f; s.naturalVib = v ("natVib") * 0.01f;
    s.vibShape = (int) v ("vibShape"); s.vibRate = v ("vibRate"); s.vibDepthCents = v ("vibDepth");
    s.vibDelayMs = v ("vibDelay"); s.vibOnsetMs = v ("vibOnset");
    s.transpose = v ("transpose"); s.fineCents = v ("fine"); s.formantSemis = v ("formant");
    s.throat = v ("throat") * 0.01f; s.formantPreserve = v ("formantPreserve") > 0.5f;
    uint16_t mask = 0;
    for (int i = 0; i < 12; ++i)
        if (noteParams[(size_t) i]->load() > 0.5f) mask |= (uint16_t) (1u << i);
    s.customMask = mask;
    for (size_t k = 0; k < s.harmony.size(); ++k)
        s.harmony[k] = { (int) harmonyParams[k][0]->load(), (float) xaza::dsp::dbToGain (harmonyParams[k][1]->load()), harmonyParams[k][2]->load() * 0.01f };
}

void PitchCorrectorProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    readSettings();
    engine.prepare (sampleRate, jmax (1, getTotalNumOutputChannels()));
    currentLatency = engine.getLatency();
    setLatencySamples (currentLatency);
    bypassDelay.prepare (2, 2 * (int) std::ceil (sampleRate / tn::lowestDetectableHz) + 8);
    bypassDelay.setDelay (currentLatency);
    bypassMix.prepare (sampleRate, 0.02, bypassParam->get() ? 1.0 : 0.0);
    mixSmooth.prepare (sampleRate, 0.02, state.getRawParameterValue ("mix")->load() * 0.01);
    outGain.prepare (sampleRate, 0.02, xaza::dsp::dbToGain (state.getRawParameterValue ("output")->load()));
    for (auto& d : dryScratch) d.assign ((size_t) jmax (16, samplesPerBlock), 0.0f);
}

void PitchCorrectorProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples(), chans = jmin (2, buffer.getNumChannels());
    for (int c = getTotalNumInputChannels(); c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, n);
    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        if (m.isNoteOn()) engine.held[(size_t) m.getNoteNumber()] = true;
        else if (m.isNoteOff()) engine.held[(size_t) m.getNoteNumber()] = false;
        else if (m.isAllNotesOff() || m.isAllSoundOff()) engine.held.fill (false);
    }
    if (n == 0) return;

    bypassMix.setTarget (bypassParam->get() ? 1.0 : 0.0);
    const bool bypassActive = bypassMix.isSmoothing() || bypassMix.getCurrent() > 0.0;
    if (bypassActive && (int) dryScratch[0].size() < n)
        for (auto& d : dryScratch) d.resize ((size_t) n);   // only if the host exceeds the announced block size
    for (int c = 0; c < chans; ++c)
    {
        const float* src = buffer.getReadPointer (c);
        for (int i = 0; i < n; ++i)
        {
            const float d = bypassDelay.process (c, src[i]);
            if (bypassActive) dryScratch[(size_t) c][(size_t) i] = d;
        }
    }

    readSettings();
    mixSmooth.setTarget (state.getRawParameterValue ("mix")->load() * 0.01);
    const float m0 = (float) mixSmooth.getCurrent();
    for (int i = 0; i < n; ++i) mixSmooth.next();
    float* ptrs[2] = { buffer.getWritePointer (0), chans > 1 ? buffer.getWritePointer (1) : nullptr };
    engine.process (ptrs, chans, n, m0, (float) mixSmooth.getCurrent());
    if (engine.getLatency() != currentLatency)   // input type or live mode changed
    {
        currentLatency = engine.getLatency();
        bypassDelay.setDelay (currentLatency);
        setLatencySamples (currentLatency);
    }
    outGain.setTarget (xaza::dsp::dbToGain (state.getRawParameterValue ("output")->load()));
    for (int i = 0; i < n; ++i)
    {
        const float g = (float) outGain.next();
        for (int c = 0; c < chans; ++c) ptrs[c][i] *= g;
    }

    if (bypassActive)
        for (int i = 0; i < n; ++i)
        {
            const float b = (float) bypassMix.next();
            for (int c = 0; c < chans; ++c)
            {
                auto* d = buffer.getWritePointer (c);
                d[i] += b * (dryScratch[(size_t) c][(size_t) i] - d[i]);
            }
        }
}

const std::vector<PitchCorrectorProcessor::FactoryPreset>& PitchCorrectorProcessor::factoryPresets()
{
    // retune ms, humanize %, flex %, hard, natural vibrato %, vibrato depth ct. Key, scale and voice type are the song's: presets leave them alone.
    struct P { const char* name; float re, hu, fl, ha, nv, vd, cl = 0; };
    static const P list[] = {
        { "Init",                20,  0,  0, 0, 100,  0 },
        { "Natural Lead",        25, 60, 10, 0, 100,  0 },
        { "Transparent Polish",  60, 90, 35, 0, 100,  0 },
        { "Tight Pop",           10, 15,  0, 0, 100,  0 },
        { "Modern Trap",          4,  0,  0, 0,  60,  0 },
        { "Hard Effect",          0,  0,  0, 1,   0,  0 },
        { "Classic Effect",       0,  0,  0, 1,   0,  0, 1 },
        { "Straight Notes",      25,  0,  0, 0,  20,  0 },
        { "Backing Vocals",      12,  0,  0, 0,  50,  0 },
        { "Added Vibrato",       20, 20,  0, 0,  50, 30 },
    };
    static const std::vector<FactoryPreset> presets = []
    {
        std::vector<FactoryPreset> v;
        for (const auto& p : list)
            v.push_back ({ p.name, { { "retune", p.re }, { "humanize", p.hu }, { "flex", p.fl }, { "hard", p.ha }, { "classic", p.cl },
                                     { "natVib", p.nv }, { "vibDepth", p.vd }, { "transpose", 0.0f }, { "formant", 0.0f }, { "mix", 100.0f } } });
        // harmony: interval, level, pan of each voice. The other presets leave the harmony as it is.
        auto harmony = [&v] (const char* name, float i1, float l1, float p1, float i2, float l2, float p2)
        {
            v.push_back ({ name, { { "retune", 20.0f }, { "humanize", 40.0f }, { "flex", 0.0f }, { "hard", 0.0f }, { "classic", 0.0f }, { "natVib", 100.0f }, { "vibDepth", 0.0f }, { "transpose", 0.0f }, { "formant", 0.0f }, { "mix", 100.0f },
                                   { "h1Interval", i1 }, { "h1Level", l1 }, { "h1Pan", p1 }, { "h2Interval", i2 }, { "h2Level", l2 }, { "h2Pan", p2 } } });
        };
        harmony ("Harmony: Third Above", 2, -6, -60, 0, -6, 60);
        harmony ("Harmony: Full Chord",  2, -7, -60, 4, -9, 60);
        harmony ("Harmony: Low Thirds",  6, -6, -60, 0, -6, 60);
        harmony ("Harmony: Octaves",     9, -8, 0, 5, -14, 0);
        harmony ("Wide Double",          1, -5, -90, 1, -5, 90);
        harmony ("Harmony Off",          0, -6, -60, 0, -6, 60);
        return v;
    }();
    return presets;
}

void PitchCorrectorProcessor::applyFactoryPreset (int index)
{
    const auto& list = factoryPresets();
    if (index < 0 || index >= (int) list.size()) return;
    for (const auto& [id, value] : list[(size_t) index].values)
        if (auto* p = state.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void PitchCorrectorProcessor::getStateInformation (MemoryBlock& destData)
{
    auto s = state.copyState();
    s.setProperty ("formatVersion", 1, nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, destData);
}

void PitchCorrectorProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (state.state.getType()))
            state.replaceState (ValueTree::fromXml (*xml));
}

AudioProcessorEditor* PitchCorrectorProcessor::createEditor() { return new PitchCorrectorEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new PitchCorrectorProcessor(); }
