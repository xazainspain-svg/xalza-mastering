#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;
using xaza::mph::Params;

AudioProcessorValueTreeState::ParameterLayout MorphClipProcessor::createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout l;
    auto num = [] (const String& id, const String& name, NormalisableRange<float> r, float def, const String& unit, int decimals)
    {
        return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def,
                   AudioParameterFloatAttributes().withLabel (unit)
                       .withStringFromValueFunction ([unit, decimals] (float v, int) { return String (v, decimals) + (unit.isEmpty() ? "" : " " + unit); }));
    };
    l.add (num ("drive", "Drive", NormalisableRange<float> (0.0f, 24.0f, 0.01f), 6.0f, "dB", 1));
    l.add (num ("morph", "Morph", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 50.0f, "%", 0));
    l.add (num ("ceiling", "Ceiling", NormalisableRange<float> (-12.0f, 0.0f, 0.01f), 0.0f, "dBFS", 1));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "mode", 1 }, "Mode", StringArray { "Stereo", "Mid/Side" }, 0));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "match", 1 }, "Gain Match", false));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "delta", 1 }, "Delta", false));
    l.add (num ("mix", "Mix", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f, "%", 0));
    l.add (num ("output", "Output", NormalisableRange<float> (-12.0f, 12.0f, 0.01f), 0.0f, "dB", 1));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "bypass", 1 }, "Bypass", false));
    return l;
}

MorphClipProcessor::MorphClipProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "XazaMorphClip", createLayout())
{
    bypassParam = dynamic_cast<AudioParameterBool*> (state.getParameter ("bypass"));
}

bool MorphClipProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo()) return false;
    return layouts.getMainInputChannelSet() == out;
}

Params MorphClipProcessor::readParams() const
{
    auto v = [this] (const String& id) { return state.getRawParameterValue (id)->load(); };
    Params p;
    p.driveDb = v ("drive"); p.morph = v ("morph") / 100.0; p.ceilingDb = v ("ceiling");
    p.midSide = v ("mode") > 0.5f; p.gainMatch = v ("match") > 0.5f; p.delta = v ("delta") > 0.5f;
    p.mix = v ("mix") / 100.0; p.outputDb = v ("output");
    return p;
}

void MorphClipProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, jmax (16, samplesPerBlock), jmax (1, getTotalNumOutputChannels()));
    engine.snapParams (readParams());
    setLatencySamples (engine.latency());
    bypassDelay.prepare (2, engine.latency()); bypassDelay.setDelay (engine.latency());
    bypassMix.prepare (sampleRate, 0.02, bypassParam->get() ? 1.0 : 0.0);
    for (auto& d : dryScratch) d.assign ((size_t) jmax (16, samplesPerBlock), 0.0f);
}

void MorphClipProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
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

const std::vector<MorphClipProcessor::FactoryPreset>& MorphClipProcessor::factoryPresets()
{
    // drive dB, morph %, ceiling dBFS, mode (0 Stereo, 1 M/S), gain match (0/1), mix %, output dB
    struct P { const char* name; float dr, mo, ce, md, gm, mix, out; };
    static const P list[] = {
        { "Init",             6,  50,  0,  0, 0, 100, 0 },
        { "Soft Glue",        6,  0,   0,  0, 0, 100, -1 },
        { "Hard Loud",        9,  100, 0,  0, 0, 100, 0 },
        { "Balanced Edge",    9,  60,  0,  0, 0, 100, -0.5f },
        { "Mid Only Punch",   9,  70,  0,  1, 0, 100, 0 },
        { "Match Audition",   6,  50,  0,  0, 1, 100, 0 },
        { "Parallel Crunch",  18, 80,  -2, 0, 0, 35,  0 },
        { "Wide Safe",        6,  30,  0,  1, 0, 100, 0 },
    };
    static const std::vector<FactoryPreset> presets = []
    {
        std::vector<FactoryPreset> v;
        for (const auto& p : list)
            v.push_back ({ p.name, { { "drive", p.dr }, { "morph", p.mo }, { "ceiling", p.ce }, { "mode", p.md }, { "match", p.gm }, { "delta", 0.0f }, { "mix", p.mix }, { "output", p.out } } });
        return v;
    }();
    return presets;
}

void MorphClipProcessor::applyFactoryPreset (int index)
{
    const auto& list = factoryPresets();
    if (index < 0 || index >= (int) list.size()) return;
    for (const auto& [id, value] : list[(size_t) index].values)
        if (auto* p = state.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void MorphClipProcessor::getStateInformation (MemoryBlock& destData)
{
    auto s = state.copyState();
    s.setProperty ("formatVersion", 1, nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, destData);
}

void MorphClipProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (state.state.getType()))
            state.replaceState (ValueTree::fromXml (*xml));
}

AudioProcessorEditor* MorphClipProcessor::createEditor() { return new MorphClipEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new MorphClipProcessor(); }
