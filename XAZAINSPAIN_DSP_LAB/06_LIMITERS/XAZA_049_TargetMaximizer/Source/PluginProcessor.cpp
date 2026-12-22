#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;
using xaza::tmx::Params;

AudioProcessorValueTreeState::ParameterLayout TargetMaximizerProcessor::createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout l;
    auto num = [] (const String& id, const String& name, NormalisableRange<float> r, float def, const String& unit, int decimals)
    {
        return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def,
                   AudioParameterFloatAttributes().withLabel (unit)
                       .withStringFromValueFunction ([unit, decimals] (float v, int) { return String (v, decimals) + (unit.isEmpty() ? "" : " " + unit); }));
    };
    l.add (num ("gain", "Gain", NormalisableRange<float> (0.0f, 24.0f, 0.01f), 0.0f, "dB", 1));
    l.add (num ("ceiling", "Ceiling", NormalisableRange<float> (-12.0f, 0.0f, 0.01f), -0.3f, "dBFS", 1));
    NormalisableRange<float> rr (5.0f, 1000.0f, 0.1f); rr.setSkewForCentre (100.0f);
    l.add (num ("release", "Release", rr, 100.0f, "ms", 0));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "style", 1 }, "Style", StringArray { "Punch", "Clean", "Smooth" }, 1));
    l.add (num ("link", "Stereo Link", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f, "%", 0));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "auto", 1 }, "Auto Gain", false));
    l.add (num ("target", "Target", NormalisableRange<float> (-20.0f, -5.0f, 0.1f), -10.0f, "LUFS", 1));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "delta", 1 }, "Delta", false));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "bypass", 1 }, "Bypass", false));
    return l;
}

TargetMaximizerProcessor::TargetMaximizerProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "XazaTargetMaximizer", createLayout())
{
    bypassParam = dynamic_cast<AudioParameterBool*> (state.getParameter ("bypass"));
}

bool TargetMaximizerProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo()) return false;
    return layouts.getMainInputChannelSet() == out;
}

Params TargetMaximizerProcessor::readParams() const
{
    auto v = [this] (const String& id) { return state.getRawParameterValue (id)->load(); };
    Params p;
    p.gainDb = v ("gain"); p.ceilingDb = v ("ceiling"); p.releaseMs = v ("release");
    p.style = (int) v ("style"); p.autoGain = v ("auto") > 0.5f; p.targetLufs = v ("target");
    p.link = v ("link") / 100.0; p.delta = v ("delta") > 0.5f;
    return p;
}

void TargetMaximizerProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, jmax (16, samplesPerBlock), jmax (1, getTotalNumOutputChannels()));
    engine.snapParams (readParams());
    engine.setAutoOffsetDb (savedOffsetDb.load());
    setLatencySamples (engine.latency());
    bypassDelay.prepare (2, engine.latency()); bypassDelay.setDelay (engine.latency());
    bypassMix.prepare (sampleRate, 0.02, bypassParam->get() ? 1.0 : 0.0);
    for (auto& d : dryScratch) d.assign ((size_t) jmax (16, samplesPerBlock), 0.0f);
}

void TargetMaximizerProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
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

    if (offsetPending.exchange (false)) engine.setAutoOffsetDb (savedOffsetDb.load());
    engine.setParams (readParams());
    float* ptrs[2] = { buffer.getWritePointer (0), chans > 1 ? buffer.getWritePointer (1) : nullptr };
    engine.process (ptrs, n);
    savedOffsetDb.store (engine.autoOffsetDb());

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

const std::vector<TargetMaximizerProcessor::FactoryPreset>& TargetMaximizerProcessor::factoryPresets()
{
    // gain dB, ceiling dBFS, release ms, style (0 Punch, 1 Clean, 2 Smooth), link %, target LUFS
    struct P { const char* name; float ga, ce, re, st, li, ta; };
    static const P list[] = {
        { "Init",                0, -0.3f, 100, 1, 100, -10 },
        { "Streaming -14",       3, -1.0f, 150, 2, 100, -14 },
        { "Pop -9",              6, -0.3f,  80, 1, 100,  -9 },
        { "Club -7",             9, -0.3f,  50, 0, 100,  -7 },
        { "Punchy Drums",        5, -0.3f,  30, 0, 100, -10 },
        { "Smooth Acoustic",     3, -0.5f, 300, 2, 100, -12 },
        { "Wide Mix",            5, -0.3f, 100, 1,  60, -10 },
        { "Broadcast -16",       2, -1.0f, 200, 2, 100, -16 },
    };
    static const std::vector<FactoryPreset> presets = []
    {
        std::vector<FactoryPreset> v;
        for (const auto& p : list)
            v.push_back ({ p.name, { { "gain", p.ga }, { "ceiling", p.ce }, { "release", p.re }, { "style", p.st }, { "link", p.li }, { "target", p.ta }, { "delta", 0.0f } } });
        return v;
    }();
    return presets;
}

void TargetMaximizerProcessor::applyFactoryPreset (int index)
{
    const auto& list = factoryPresets();
    if (index < 0 || index >= (int) list.size()) return;
    for (const auto& [id, value] : list[(size_t) index].values)
        if (auto* p = state.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void TargetMaximizerProcessor::getStateInformation (MemoryBlock& destData)
{
    auto s = state.copyState();
    s.setProperty ("formatVersion", 1, nullptr);
    s.setProperty ("autoOffsetDb", savedOffsetDb.load(), nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, destData);
}

void TargetMaximizerProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (state.state.getType()))
        {
            auto t = ValueTree::fromXml (*xml);
            savedOffsetDb.store ((double) t.getProperty ("autoOffsetDb", 0.0)); offsetPending.store (true);
            state.replaceState (t);
        }
}

AudioProcessorEditor* TargetMaximizerProcessor::createEditor() { return new TargetMaximizerEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new TargetMaximizerProcessor(); }
