#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;

namespace ids
{
    static const char* input = "input";       static const char* output = "output";   static const char* ratio = "ratio";
    static const char* attack = "attack";     static const char* release = "release"; static const char* harmonics = "harmonics";
    static const char* detector = "detector"; static const char* mix = "mix";         static const char* bypass = "bypass";
}

AudioProcessorValueTreeState::ParameterLayout CharacterCompProcessor::createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout l;
    auto num = [] (const char* id, const char* name, float lo, float hi, float def, const char* unit, int decimals, float centre = 0.0f)
    {
        NormalisableRange<float> r (lo, hi, 0.01f);
        if (centre > 0.0f) r.setSkewForCentre (centre);
        const String u (unit);
        return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def,
                                                      AudioParameterFloatAttributes().withLabel (u)
                                                          .withStringFromValueFunction ([u, decimals] (float v, int) { return String (v, decimals) + (u.isEmpty() ? "" : " " + u); }));
    };
    auto choice = [] (const char* id, const char* name, StringArray items, int def) { return std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, items, def); };
    l.add (num (ids::input, "Input", 0.0f, 30.0f, 0.0f, "dB", 1));
    l.add (num (ids::output, "Output", -24.0f, 24.0f, 0.0f, "dB", 1));
    l.add (choice (ids::ratio, "Ratio", { "1:1", "2:1", "3:1", "4:1", "6:1", "10:1", "20:1", "Nuke" }, 3));
    l.add (num (ids::attack, "Attack", 0.05f, 30.0f, 5.0f, "ms", 2, 3.0f));
    l.add (num (ids::release, "Release", 50.0f, 3600.0f, 300.0f, "ms", 0, 400.0f));
    l.add (choice (ids::harmonics, "Harmonics", { "Clean", "2nd", "3rd" }, 0));
    l.add (choice (ids::detector, "Detector", { "Normal", "HP", "Band" }, 0));
    l.add (num (ids::mix, "Mix", 0.0f, 100.0f, 100.0f, "%", 0));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { ids::bypass, 1 }, "Bypass", false));
    return l;
}

CharacterCompProcessor::CharacterCompProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "XazaCharacterComp", createLayout())
{
    bypassParam = dynamic_cast<AudioParameterBool*> (state.getParameter (ids::bypass));
}

bool CharacterCompProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo()) return false;
    return layouts.getMainInputChannelSet() == out;
}

xaza::chr::Params CharacterCompProcessor::readParams() const
{
    auto v = [this] (const char* id) { return state.getRawParameterValue (id)->load(); };
    xaza::chr::Params p;
    p.inputDb = v (ids::input);
    p.outputDb = v (ids::output);
    p.ratioIndex = jlimit (0, 7, (int) v (ids::ratio));
    p.attackMs = v (ids::attack);
    p.releaseMs = v (ids::release);
    p.harmonics = (xaza::chr::Harmonics) jlimit (0, 2, (int) v (ids::harmonics));
    p.detector = (xaza::chr::Detector) jlimit (0, 2, (int) v (ids::detector));
    p.mix = v (ids::mix) * 0.01;
    return p;
}

double CharacterCompProcessor::staticCurveDb (double levelDb) const
{
    const auto p = readParams();
    return xaza::chr::steadyOutputDb (levelDb, p);
}

void CharacterCompProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    const int chans = jmax (1, getTotalNumOutputChannels());
    engine.prepare (sampleRate, jmax (16, samplesPerBlock), chans);
    engine.snapParams (readParams());
    setLatencySamples (engine.latency());
    bypassDelay.prepare (2, engine.latency());
    bypassDelay.setDelay (engine.latency());
    bypassMix.prepare (sampleRate, 0.02, bypassParam->get() ? 1.0 : 0.0);
    for (auto& d : dryScratch) d.assign ((size_t) jmax (16, samplesPerBlock), 0.0f);
    historyInterval = jmax (64, (int) (sampleRate / 60.0));
}

void CharacterCompProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    const xazaui::VisualTap::Block visualBlock (visualTap, buffer);
    ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples(), chans = jmin (2, buffer.getNumChannels());
    for (int c = getTotalNumInputChannels(); c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, n);
    if (n == 0) return;

    bypassMix.setTarget (bypassParam->get() ? 1.0 : 0.0);
    const bool bypassActive = bypassMix.isSmoothing() || bypassMix.getCurrent() > 0.0;
    if ((int) dryScratch[0].size() < n)
        for (auto& d : dryScratch) d.resize ((size_t) n);   // only if the host exceeds the announced block size
    for (int c = 0; c < chans; ++c)   // dry path delayed by the engine latency (always run, so the line stays current)
    {
        const float* src = buffer.getReadPointer (c);
        for (int i = 0; i < n; ++i) dryScratch[(size_t) c][(size_t) i] = bypassDelay.process (c, src[i]);
    }

    engine.setParams (readParams());
    float* ptrs[2] = { buffer.getWritePointer (0), chans > 1 ? buffer.getWritePointer (1) : nullptr };
    engine.process (ptrs, n);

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

    auto& m = meters();
    accIn = jmax (accIn, m.inputPeakDb.load());
    accOut = jmax (accOut, m.outputPeakDb.load());
    accGr = jmin (accGr, m.gainReductionDb.load());
    historyCount += n;
    if (historyCount >= historyInterval)
    {
        const int w = historyWrite.load (std::memory_order_relaxed);
        history[(size_t) w].inDb.store (accIn, std::memory_order_relaxed);
        history[(size_t) w].outDb.store (accOut, std::memory_order_relaxed);
        history[(size_t) w].grDb.store (accGr, std::memory_order_relaxed);
        historyWrite.store ((w + 1) % historySize, std::memory_order_release);
        accIn = accOut = -120.0f; accGr = 0.0f;
        historyCount = 0;
    }
}

const std::vector<CharacterCompProcessor::FactoryPreset>& CharacterCompProcessor::factoryPresets()
{
    // input dB, output dB, ratio (0 1:1 .. 7 Nuke), attack ms, release ms, harmonics (0 Clean / 1 2nd / 2 3rd), detector (0 Normal / 1 HP / 2 Band), mix %
    auto pr = [] (const char* name, float in, float out, float ra, float at, float re, float hm, float de, float mx)
    { return FactoryPreset { name, { { "input", in }, { "output", out }, { "ratio", ra }, { "attack", at }, { "release", re }, { "harmonics", hm }, { "detector", de }, { "mix", mx } } }; };
    static const std::vector<FactoryPreset> presets {
        pr ("Init",                    0,  0, 3,  5,    300, 0, 0, 100),
        pr ("Warm 1:1 Tone",           6, -6, 0,  5,    300, 1, 0, 100),
        pr ("Vocal Even 3:1",          8, -2, 2,  3,    250, 1, 1, 100),
        pr ("Vocal De-Ess Band 6:1",  10, -3, 4,  0.5,  150, 0, 2, 100),
        pr ("Bass 4:1 HP Detector",   10, -2, 3, 10,    400, 1, 1, 100),
        pr ("Drums 10:1 Crunch",      14, -2, 5,  1,    120, 2, 0, 100),
        pr ("Room Nuke",              16,  2, 7,  0.2,  200, 2, 1, 100),
        pr ("Parallel Nuke",          20,  6, 7,  0.05, 300, 2, 0,  35),
    };
    return presets;
}

void CharacterCompProcessor::applyFactoryPreset (int index)
{
    const auto& list = factoryPresets();
    if (index < 0 || index >= (int) list.size()) return;
    for (const auto& [id, value] : list[(size_t) index].values)
        if (auto* p = state.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void CharacterCompProcessor::getStateInformation (MemoryBlock& destData)
{
    auto s = state.copyState();
    s.setProperty ("formatVersion", 1, nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, destData);
}

void CharacterCompProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (state.state.getType()))
            state.replaceState (ValueTree::fromXml (*xml));
}

AudioProcessorEditor* CharacterCompProcessor::createEditor() { return new CharacterCompEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new CharacterCompProcessor(); }
