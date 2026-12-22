#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;
using xaza::sgl::Params;

AudioProcessorValueTreeState::ParameterLayout StageLimiterProcessor::createLayout()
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
    l.add (num ("headroom", "Stage 1 Headroom", NormalisableRange<float> (0.0f, 6.0f, 0.01f), 2.0f, "dB", 1));
    NormalisableRange<float> sr (50.0f, 3000.0f, 1.0f); sr.setSkewForCentre (400.0f);
    l.add (num ("slow", "Slow Release", sr, 400.0f, "ms", 0));
    NormalisableRange<float> fr (1.0f, 300.0f, 0.1f); fr.setSkewForCentre (20.0f);
    l.add (num ("fast", "Fast Release", fr, 20.0f, "ms", 1));
    l.add (num ("auto", "Auto Release", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 50.0f, "%", 0));
    l.add (num ("link", "Stereo Link", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f, "%", 0));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "delta", 1 }, "Delta", false));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "bypass", 1 }, "Bypass", false));
    return l;
}

StageLimiterProcessor::StageLimiterProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "XazaStageLimiter", createLayout())
{
    bypassParam = dynamic_cast<AudioParameterBool*> (state.getParameter ("bypass"));
}

bool StageLimiterProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo()) return false;
    return layouts.getMainInputChannelSet() == out;
}

Params StageLimiterProcessor::readParams() const
{
    auto v = [this] (const String& id) { return state.getRawParameterValue (id)->load(); };
    Params p;
    p.inputDb = v ("input"); p.ceilingDb = v ("ceiling"); p.headroomDb = v ("headroom");
    p.slowReleaseMs = v ("slow"); p.fastReleaseMs = v ("fast"); p.autoRelease = v ("auto") / 100.0;
    p.link = v ("link") / 100.0; p.delta = v ("delta") > 0.5f;
    return p;
}

void StageLimiterProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, jmax (16, samplesPerBlock), jmax (1, getTotalNumOutputChannels()));
    engine.snapParams (readParams());
    setLatencySamples (engine.latency());
    bypassDelay.prepare (2, engine.latency()); bypassDelay.setDelay (engine.latency());
    bypassMix.prepare (sampleRate, 0.02, bypassParam->get() ? 1.0 : 0.0);
    for (auto& d : dryScratch) d.assign ((size_t) jmax (16, samplesPerBlock), 0.0f);
}

void StageLimiterProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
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

const std::vector<StageLimiterProcessor::FactoryPreset>& StageLimiterProcessor::factoryPresets()
{
    // input dB, ceiling dBFS, headroom dB, slow ms, fast ms, auto %, link %
    struct P { const char* name; float in, ce, hr, sl, fa, au, li; };
    static const P list[] = {
        { "Init",               0, -0.3f, 2, 400, 20, 50, 100 },
        { "Transparent +3",     3, -0.3f, 2, 600, 30, 70, 100 },
        { "Loud +6",            6, -0.3f, 1.5f, 400, 15, 60, 100 },
        { "Very Loud +9",       9, -0.3f, 1, 300, 10, 80, 100 },
        { "Punchy (fast only)", 4, -0.3f, 6, 400, 8, 0, 100 },
        { "Smooth Bass",        5, -0.5f, 0.5f, 800, 60, 100, 100 },
        { "Wide Stereo",        4, -0.3f, 2, 400, 20, 50, 60 },
        { "Streaming -1 dBFS",  6, -1.0f, 2, 500, 25, 60, 100 },
    };
    static const std::vector<FactoryPreset> presets = []
    {
        std::vector<FactoryPreset> v;
        for (const auto& p : list)
            v.push_back ({ p.name, { { "input", p.in }, { "ceiling", p.ce }, { "headroom", p.hr }, { "slow", p.sl }, { "fast", p.fa }, { "auto", p.au }, { "link", p.li }, { "delta", 0.0f } } });
        return v;
    }();
    return presets;
}

void StageLimiterProcessor::applyFactoryPreset (int index)
{
    const auto& list = factoryPresets();
    if (index < 0 || index >= (int) list.size()) return;
    for (const auto& [id, value] : list[(size_t) index].values)
        if (auto* p = state.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void StageLimiterProcessor::getStateInformation (MemoryBlock& destData)
{
    auto s = state.copyState();
    s.setProperty ("formatVersion", 1, nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, destData);
}

void StageLimiterProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (state.state.getType()))
            state.replaceState (ValueTree::fromXml (*xml));
}

AudioProcessorEditor* StageLimiterProcessor::createEditor() { return new StageLimiterEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new StageLimiterProcessor(); }
