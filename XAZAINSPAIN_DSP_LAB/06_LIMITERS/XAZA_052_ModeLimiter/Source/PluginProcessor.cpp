#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;
using xaza::mdl::Params;

AudioProcessorValueTreeState::ParameterLayout ModeLimiterProcessor::createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout l;
    auto num = [] (const String& id, const String& name, NormalisableRange<float> r, float def, const String& unit, int decimals)
    {
        return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def,
                   AudioParameterFloatAttributes().withLabel (unit)
                       .withStringFromValueFunction ([unit, decimals] (float v, int) { return String (v, decimals) + (unit.isEmpty() ? "" : " " + unit); }));
    };
    l.add (num ("input", "Input", NormalisableRange<float> (0.0f, 24.0f, 0.01f), 0.0f, "dB", 1));
    l.add (num ("ceiling", "Ceiling", NormalisableRange<float> (-12.0f, 0.0f, 0.01f), -0.3f, "dBFS", 1));
    NormalisableRange<float> rr (5.0f, 1000.0f, 0.1f); rr.setSkewForCentre (100.0f);
    l.add (num ("release", "Release", rr, 100.0f, "ms", 0));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "mode", 1 }, "Mode", StringArray { "Modern", "Classic", "Aggressive", "Soft" }, 0));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "isp", 1 }, "Inter-sample Peaks", false));
    l.add (num ("link", "Stereo Link", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f, "%", 0));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "delta", 1 }, "Delta", false));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "bypass", 1 }, "Bypass", false));
    return l;
}

ModeLimiterProcessor::ModeLimiterProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "XazaModeLimiter", createLayout())
{
    bypassParam = dynamic_cast<AudioParameterBool*> (state.getParameter ("bypass"));
}

bool ModeLimiterProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo()) return false;
    return layouts.getMainInputChannelSet() == out;
}

Params ModeLimiterProcessor::readParams() const
{
    auto v = [this] (const String& id) { return state.getRawParameterValue (id)->load(); };
    Params p;
    p.inputDb = v ("input"); p.ceilingDb = v ("ceiling"); p.releaseMs = v ("release");
    p.mode = (int) v ("mode"); p.isp = v ("isp") > 0.5f; p.link = v ("link") / 100.0;
    p.delta = v ("delta") > 0.5f;
    return p;
}

void ModeLimiterProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, jmax (16, samplesPerBlock), jmax (1, getTotalNumOutputChannels()));
    engine.snapParams (readParams());
    setLatencySamples (engine.latency());
    bypassDelay.prepare (2, engine.latency()); bypassDelay.setDelay (engine.latency());
    bypassMix.prepare (sampleRate, 0.02, bypassParam->get() ? 1.0 : 0.0);
    for (auto& d : dryScratch) d.assign ((size_t) jmax (16, samplesPerBlock), 0.0f);
}

void ModeLimiterProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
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

const std::vector<ModeLimiterProcessor::FactoryPreset>& ModeLimiterProcessor::factoryPresets()
{
    // input dB, ceiling dBFS, release ms, mode (0 Modern, 1 Classic, 2 Aggressive, 3 Soft), ISP, link %
    struct P { const char* name; float in, ce, re, md, ip, li; };
    static const P list[] = {
        { "Init",                0, -0.3f, 100, 0, 0, 100 },
        { "Modern Master",       5, -0.3f, 100, 0, 1, 100 },
        { "Classic Smooth",      5, -0.3f, 200, 1, 1, 100 },
        { "Aggressive Loud",     9, -0.3f,  40, 2, 0, 100 },
        { "Soft Glue",           4, -0.5f, 150, 3, 0, 100 },
        { "Streaming -1 dBTP",   6, -1.0f, 120, 0, 1, 100 },
        { "Drum Bus Catch",      6, -0.3f,  30, 2, 0,  80 },
        { "Wide Mix",            4, -0.3f, 100, 0, 1,  60 },
    };
    static const std::vector<FactoryPreset> presets = []
    {
        std::vector<FactoryPreset> v;
        for (const auto& p : list)
            v.push_back ({ p.name, { { "input", p.in }, { "ceiling", p.ce }, { "release", p.re }, { "mode", p.md }, { "isp", p.ip }, { "link", p.li }, { "delta", 0.0f } } });
        return v;
    }();
    return presets;
}

void ModeLimiterProcessor::applyFactoryPreset (int index)
{
    const auto& list = factoryPresets();
    if (index < 0 || index >= (int) list.size()) return;
    for (const auto& [id, value] : list[(size_t) index].values)
        if (auto* p = state.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void ModeLimiterProcessor::getStateInformation (MemoryBlock& destData)
{
    auto s = state.copyState();
    s.setProperty ("formatVersion", 1, nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, destData);
}

void ModeLimiterProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (state.state.getType()))
            state.replaceState (ValueTree::fromXml (*xml));
}

AudioProcessorEditor* ModeLimiterProcessor::createEditor() { return new ModeLimiterEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ModeLimiterProcessor(); }
