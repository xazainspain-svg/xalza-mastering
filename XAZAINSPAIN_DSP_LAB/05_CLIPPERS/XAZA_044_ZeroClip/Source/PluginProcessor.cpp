#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;
using xaza::zcl::Params;

AudioProcessorValueTreeState::ParameterLayout ZeroClipProcessor::createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout l;
    auto num = [] (const String& id, const String& name, NormalisableRange<float> r, float def, const String& unit, int decimals)
    {
        return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def,
                   AudioParameterFloatAttributes().withLabel (unit)
                       .withStringFromValueFunction ([unit, decimals] (float v, int) { return String (v, decimals) + (unit.isEmpty() ? "" : " " + unit); }));
    };
    l.add (num ("input", "Input", NormalisableRange<float> (0.0f, 24.0f, 0.01f), 0.0f, "dB", 1));
    l.add (num ("ceiling", "Ceiling", NormalisableRange<float> (-12.0f, 0.0f, 0.01f), 0.0f, "dBFS", 1));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "shape", 1 }, "Curve", StringArray { "Hard", "Cubic", "Tanh", "Algebraic" }, 0));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "os", 1 }, "Oversampling", StringArray { "Off", "2x", "4x", "8x" }, 0));
    l.add (num ("mix", "Mix", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f, "%", 0));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "delta", 1 }, "Delta", false));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "match", 1 }, "Gain Match", false));
    l.add (num ("output", "Output", NormalisableRange<float> (-12.0f, 12.0f, 0.01f), 0.0f, "dB", 1));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "bypass", 1 }, "Bypass", false));
    return l;
}

ZeroClipProcessor::ZeroClipProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "XazaZeroClip", createLayout())
{
    bypassParam = dynamic_cast<AudioParameterBool*> (state.getParameter ("bypass"));
}

bool ZeroClipProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo()) return false;
    return layouts.getMainInputChannelSet() == out;
}

Params ZeroClipProcessor::readParams() const
{
    auto v = [this] (const String& id) { return state.getRawParameterValue (id)->load(); };
    Params p;
    p.inputDb = v ("input"); p.ceilingDb = v ("ceiling");
    p.shape = (xaza::zcl::Shape) jlimit (0, 3, (int) v ("shape"));
    p.oversampling = jlimit (0, 3, (int) v ("os")); p.mix = v ("mix") / 100.0;
    p.delta = v ("delta") > 0.5f; p.gainMatch = v ("match") > 0.5f;
    p.outputDb = v ("output");
    return p;
}

void ZeroClipProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, jmax (16, samplesPerBlock), jmax (1, getTotalNumOutputChannels()));
    engine.snapParams (readParams());
    setLatencySamples (engine.latency());
    int maxLat = 0;
    for (int o = 0; o < 4; ++o) maxLat = jmax (maxLat, engine.latencyFor (o));
    bypassDelay.prepare (2, maxLat); bypassDelay.setDelay (engine.latency());
    bypassMix.prepare (sampleRate, 0.02, bypassParam->get() ? 1.0 : 0.0);
    for (auto& d : dryScratch) d.assign ((size_t) jmax (16, samplesPerBlock), 0.0f);
}

void ZeroClipProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    const xazaui::VisualTap::Block visualBlock (visualTap, buffer);
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples(), chans = jmin (2, buffer.getNumChannels());
    for (int c = getTotalNumInputChannels(); c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, n);
    if (n == 0) return;

    engine.setParams (readParams());
    if (engine.latency() != getLatencySamples())   // oversampling mode changed: tell the host, realign bypass
    {
        setLatencySamples (engine.latency());
        bypassDelay.setDelay (engine.latency());
    }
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

const std::vector<ZeroClipProcessor::FactoryPreset>& ZeroClipProcessor::factoryPresets()
{
    // input dB, ceiling dBFS, curve (0 Hard, 1 Cubic, 2 Tanh, 3 Algebraic), oversampling (0 Off, 1 2x, 2 4x, 3 8x), mix %, gain match (0/1), output dB
    struct P { const char* name; float in, ce, sh, os, mix, gm, out; };
    static const P list[] = {
        { "Init",              0,  0,  0, 0, 100, 0, 0 },
        { "Zero Latency Hard", 3,  0,  0, 0, 100, 0, 0 },
        { "Clean 4x",          6,  0,  0, 2, 100, 0, 0 },
        { "Cubic Round 2x",    6,  0,  1, 1, 100, 0, 0 },
        { "Tanh Warm 8x",      9,  0,  2, 3, 100, 0, -1 },
        { "Parallel Grit",     12, 0,  1, 1, 40,  0, 0 },
        { "Match Compare",     6,  0,  0, 2, 100, 1, 0 },
        { "Tracking Safety",   0,  -0.3f, 3, 0, 100, 0, 0 },
    };
    static const std::vector<FactoryPreset> presets = []
    {
        std::vector<FactoryPreset> v;
        for (const auto& p : list)
            v.push_back ({ p.name, { { "input", p.in }, { "ceiling", p.ce }, { "shape", p.sh }, { "os", p.os }, { "mix", p.mix }, { "match", p.gm }, { "delta", 0.0f }, { "output", p.out } } });
        return v;
    }();
    return presets;
}

void ZeroClipProcessor::applyFactoryPreset (int index)
{
    const auto& list = factoryPresets();
    if (index < 0 || index >= (int) list.size()) return;
    for (const auto& [id, value] : list[(size_t) index].values)
        if (auto* p = state.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void ZeroClipProcessor::getStateInformation (MemoryBlock& destData)
{
    auto s = state.copyState();
    s.setProperty ("formatVersion", 1, nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, destData);
}

void ZeroClipProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (state.state.getType()))
            state.replaceState (ValueTree::fromXml (*xml));
}

AudioProcessorEditor* ZeroClipProcessor::createEditor() { return new ZeroClipEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ZeroClipProcessor(); }
