#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;
using namespace xaza::mbsat;

static const StringArray characterNames { "Soft", "Warm", "Smooth", "Knee", "Hard" };

AudioProcessorValueTreeState::ParameterLayout MultibandSaturatorProcessor::createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout l;
    auto num = [] (const String& id, const String& name, float lo, float hi, float def, const char* unit, int decimals, float centre = 0.0f)
    {
        NormalisableRange<float> r (lo, hi, 0.01f);
        if (centre > 0.0f) r.setSkewForCentre (centre);
        const String u (unit);
        return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def,
                                                      AudioParameterFloatAttributes().withLabel (u)
                                                          .withStringFromValueFunction ([u, decimals] (float v, int) { return String (v, decimals) + (u.isEmpty() ? "" : " " + u); }));
    };
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "bands", 1 }, "Bands", StringArray { "2", "3", "4" }, 1));
    const float xoDef[3] = { 120.0f, 1000.0f, 6000.0f };
    for (int i = 0; i < 3; ++i)
        l.add (num ("xo" + String (i + 1), "Crossover " + String (i + 1), 20.0f, 20000.0f, xoDef[i], "Hz", 0, 1000.0f));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "os", 1 }, "Oversampling", StringArray { "2x", "4x", "8x" }, 1));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "levelcomp", 1 }, "Level Compensation", true));
    l.add (num ("mix", "Mix", 0.0f, 100.0f, 100.0f, "%", 0));
    l.add (num ("output", "Output", -24.0f, 12.0f, 0.0f, "dB", 1));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "delta", 1 }, "Delta", false));
    for (int b = 0; b < maxBands; ++b)
    {
        const String n = "Band " + String (b + 1) + " ";
        l.add (std::make_unique<AudioParameterBool> (ParameterID { bandId (b, "on"), 1 }, n + "On", true));
        l.add (std::make_unique<AudioParameterBool> (ParameterID { bandId (b, "solo"), 1 }, n + "Solo", false));
        l.add (num (bandId (b, "drive"), n + "Drive", 0.0f, 36.0f, 6.0f, "dB", 1));
        l.add (std::make_unique<AudioParameterChoice> (ParameterID { bandId (b, "char"), 1 }, n + "Character", characterNames, 0));
        l.add (num (bandId (b, "even"), n + "Even", 0.0f, 100.0f, 0.0f, "%", 0));
        l.add (num (bandId (b, "mix"), n + "Mix", 0.0f, 100.0f, 100.0f, "%", 0));
        l.add (num (bandId (b, "trim"), n + "Trim", -24.0f, 12.0f, 0.0f, "dB", 1));
    }
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "bypass", 1 }, "Bypass", false));
    return l;
}

MultibandSaturatorProcessor::MultibandSaturatorProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "XazaMultibandSaturator", createLayout())
{
    bypassParam = dynamic_cast<AudioParameterBool*> (state.getParameter ("bypass"));
    setLatencySamples (Engine::osTapsFor (48000.0) - 1);   // until prepareToPlay gives the real rate
}

bool MultibandSaturatorProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo()) return false;
    return layouts.getMainInputChannelSet() == out;
}

Params MultibandSaturatorProcessor::readParams() const
{
    auto v = [this] (const String& id) { return state.getRawParameterValue (id)->load(); };
    Params p;
    p.numBands = 2 + (int) v ("bands");
    for (int i = 0; i < 3; ++i) p.crossoverHz[(size_t) i] = v ("xo" + String (i + 1));
    p.oversamplingIndex = jlimit (0, numFactors - 1, (int) v ("os"));
    p.levelComp = v ("levelcomp") > 0.5f;
    p.mix = v ("mix") * 0.01;
    p.outputDb = v ("output");
    p.delta = v ("delta") > 0.5f;
    for (int b = 0; b < maxBands; ++b)
    {
        auto& bp = p.bands[(size_t) b];
        bp.on = v (bandId (b, "on")) > 0.5f;
        bp.solo = v (bandId (b, "solo")) > 0.5f;
        bp.driveDb = v (bandId (b, "drive"));
        bp.character = (Character) jlimit (0, 4, (int) v (bandId (b, "char")));
        bp.even = v (bandId (b, "even")) * 0.01;
        bp.mix = v (bandId (b, "mix")) * 0.01;
        bp.trimDb = v (bandId (b, "trim"));
    }
    return p;
}

void MultibandSaturatorProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    const int chans = jmax (1, getTotalNumOutputChannels());
    engine.prepare (sampleRate, jmax (16, samplesPerBlock), chans);
    engine.snapParams (readParams());
    setLatencySamples (engine.latency());
    bypassDelay.prepare (chans, engine.latency());
    bypassDelay.setDelay (engine.latency());
    bypassMix.prepare (sampleRate, 0.02, bypassParam->get() ? 1.0 : 0.0);
    for (auto& d : dryScratch) d.assign ((size_t) jmax (16, samplesPerBlock), 0.0f);
}

void MultibandSaturatorProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    const xazaui::VisualTap::Block visualBlock (visualTap, buffer);
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples(), chans = jmin (2, buffer.getNumChannels());
    for (int c = getTotalNumInputChannels(); c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, n);
    if (n == 0) return;

    bypassMix.setTarget (bypassParam->get() ? 1.0 : 0.0);
    const bool bypassActive = bypassMix.isSmoothing() || bypassMix.getCurrent() > 0.0;

    // latency-compensated dry copy for bypass (the host timeline stays aligned)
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
}

const std::vector<MultibandSaturatorProcessor::FactoryPreset>& MultibandSaturatorProcessor::factoryPresets()
{
    // band values: drive, character (0 Soft, 1 Warm, 2 Smooth, 3 Knee, 4 Hard), even %, mix %, trim
    auto preset = [] (const char* name, int bands, std::array<float, 3> xo, int os,
                      std::array<std::array<float, 5>, 4> b, float mix = 100.0f)
    {
        FactoryPreset p { name, {} };
        p.values.push_back ({ "bands", (float) (bands - 2) });
        for (int i = 0; i < 3; ++i) p.values.push_back ({ "xo" + String (i + 1), xo[(size_t) i] });
        p.values.push_back ({ "os", (float) os });
        p.values.push_back ({ "mix", mix });
        for (int k = 0; k < 4; ++k)
        {
            const auto& v = b[(size_t) k];
            p.values.push_back ({ bandId (k, "on"), 1.0f });
            p.values.push_back ({ bandId (k, "solo"), 0.0f });
            p.values.push_back ({ bandId (k, "drive"), v[0] });
            p.values.push_back ({ bandId (k, "char"), v[1] });
            p.values.push_back ({ bandId (k, "even"), v[2] });
            p.values.push_back ({ bandId (k, "mix"), v[3] });
            p.values.push_back ({ bandId (k, "trim"), v[4] });
        }
        return p;
    };
    static const std::vector<FactoryPreset> presets {
        preset ("Init",                3, { 120, 1000, 6000 }, 1, {{ { 6, 0, 0, 100, 0 }, { 6, 0, 0, 100, 0 }, { 6, 0, 0, 100, 0 }, { 6, 0, 0, 100, 0 } }}),
        preset ("Master Warmth",       3, { 150, 2500, 8000 }, 1, {{ { 4, 1, 20, 60, 0 }, { 2, 0, 10, 40, 0 }, { 1, 2, 0, 30, 0 }, { 0, 0, 0, 0, 0 } }}),
        preset ("Low-End Density",     3, { 120, 1000, 6000 }, 1, {{ { 9, 1, 30, 70, 0 }, { 0, 0, 0, 0, 0 }, { 0, 0, 0, 0, 0 }, { 0, 0, 0, 0, 0 } }}),
        preset ("Bass Harmonics",      2, { 200, 2000, 8000 }, 1, {{ { 14, 0, 40, 50, 0 }, { 0, 0, 0, 0, 0 }, { 0, 0, 0, 0, 0 }, { 0, 0, 0, 0, 0 } }}),
        preset ("Mid Presence",        3, { 300, 4000, 9000 }, 1, {{ { 0, 0, 0, 0, 0 }, { 8, 2, 15, 50, 0 }, { 0, 0, 0, 0, 0 }, { 0, 0, 0, 0, 0 } }}),
        preset ("Air Excite",          4, { 200, 2000, 9000 }, 2, {{ { 0, 0, 0, 0, 0 }, { 0, 0, 0, 0, 0 }, { 0, 0, 0, 0, 0 }, { 10, 2, 0, 35, 0 } }}),
        preset ("Drum Bus Grit",       3, { 100, 1500, 7000 }, 1, {{ { 6, 3, 10, 70, 0 }, { 12, 3, 20, 60, 0 }, { 8, 4, 0, 40, 0 }, { 0, 0, 0, 0, 0 } }}),
        preset ("Vocal Saturation",    3, { 250, 3000, 9000 }, 1, {{ { 0, 0, 0, 0, 0 }, { 9, 1, 25, 50, 0 }, { 5, 2, 0, 30, 0 }, { 0, 0, 0, 0, 0 } }}),
        preset ("Parallel Crunch",     4, { 120, 900, 5000 },  2, {{ { 18, 4, 0, 100, -6 }, { 18, 4, 0, 100, -6 }, { 18, 4, 0, 100, -6 }, { 18, 4, 0, 100, -6 } }}, 25.0f),
    };
    return presets;
}

void MultibandSaturatorProcessor::applyFactoryPreset (int index)
{
    const auto& list = factoryPresets();
    if (index < 0 || index >= (int) list.size()) return;
    for (const auto& [id, value] : list[(size_t) index].values)
        if (auto* p = state.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void MultibandSaturatorProcessor::getStateInformation (MemoryBlock& destData)
{
    auto s = state.copyState();
    s.setProperty ("formatVersion", 1, nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, destData);
}

void MultibandSaturatorProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (state.state.getType()))
            state.replaceState (ValueTree::fromXml (*xml));
}

AudioProcessorEditor* MultibandSaturatorProcessor::createEditor() { return new MultibandSaturatorEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new MultibandSaturatorProcessor(); }
