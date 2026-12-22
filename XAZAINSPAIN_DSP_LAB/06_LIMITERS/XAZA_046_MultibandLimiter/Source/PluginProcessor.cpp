#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;
using xaza::mbl::Params;

AudioProcessorValueTreeState::ParameterLayout MultibandLimiterProcessor::createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout l;
    auto num = [] (const String& id, const String& name, NormalisableRange<float> r, float def, const String& unit, int decimals)
    {
        return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def,
                   AudioParameterFloatAttributes().withLabel (unit)
                       .withStringFromValueFunction ([unit, decimals] (float v, int) { return String (v, decimals) + (unit.isEmpty() ? "" : " " + unit); }));
    };
    l.add (num ("input", "Input", NormalisableRange<float> (0.0f, 24.0f, 0.01f), 0.0f, "dB", 1));
    const float xoDef[] = { 120.0f, 1000.0f, 6000.0f }, xoLo[] = { 30.0f, 200.0f, 1500.0f }, xoHi[] = { 500.0f, 5000.0f, 16000.0f }, xoMid[] = { 120.0f, 1000.0f, 5000.0f };
    for (int k = 0; k < 3; ++k)
    {
        NormalisableRange<float> r (xoLo[k], xoHi[k], 1.0f); r.setSkewForCentre (xoMid[k]);
        l.add (num ("x" + String (k + 1), "Crossover " + String (k + 1), r, xoDef[k], "Hz", 0));
    }
    const char* bn[] = { "Low", "Low Mid", "High Mid", "High" };
    const float relDef[] = { 120.0f, 80.0f, 50.0f, 30.0f };
    for (int k = 0; k < xaza::mbl::numBands; ++k)
    {
        const String n (k + 1);
        l.add (num ("t" + n, String (bn[k]) + " Threshold", NormalisableRange<float> (-24.0f, 0.0f, 0.01f), 0.0f, "dBFS", 1));
        NormalisableRange<float> rr (1.0f, 1000.0f, 0.1f); rr.setSkewForCentre (60.0f);
        l.add (num ("r" + n, String (bn[k]) + " Release", rr, relDef[k], "ms", 0));
    }
    l.add (num ("ceiling", "Ceiling", NormalisableRange<float> (-12.0f, 0.0f, 0.01f), -0.3f, "dBFS", 1));
    NormalisableRange<float> fr (1.0f, 1000.0f, 0.1f); fr.setSkewForCentre (60.0f);
    l.add (num ("frel", "Final Release", fr, 50.0f, "ms", 0));
    l.add (num ("link", "Stereo Link", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f, "%", 0));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "bypass", 1 }, "Bypass", false));
    return l;
}

MultibandLimiterProcessor::MultibandLimiterProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "XazaMultibandLimiter", createLayout())
{
    bypassParam = dynamic_cast<AudioParameterBool*> (state.getParameter ("bypass"));
}

bool MultibandLimiterProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo()) return false;
    return layouts.getMainInputChannelSet() == out;
}

Params MultibandLimiterProcessor::readParams() const
{
    auto v = [this] (const String& id) { return state.getRawParameterValue (id)->load(); };
    Params p;
    p.inputDb = v ("input");
    for (int k = 0; k < 3; ++k) p.xoHz[(size_t) k] = v ("x" + String (k + 1));
    for (int k = 0; k < xaza::mbl::numBands; ++k)
    {
        p.thresholdDb[(size_t) k] = v ("t" + String (k + 1));
        p.releaseMs[(size_t) k] = v ("r" + String (k + 1));
    }
    p.ceilingDb = v ("ceiling"); p.finalReleaseMs = v ("frel"); p.link = v ("link") / 100.0;
    return p;
}

void MultibandLimiterProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, jmax (16, samplesPerBlock), jmax (1, getTotalNumOutputChannels()));
    engine.snapParams (readParams());
    setLatencySamples (engine.latency());
    bypassDelay.prepare (2, engine.latency()); bypassDelay.setDelay (engine.latency());
    bypassMix.prepare (sampleRate, 0.02, bypassParam->get() ? 1.0 : 0.0);
    for (auto& d : dryScratch) d.assign ((size_t) jmax (16, samplesPerBlock), 0.0f);
}

void MultibandLimiterProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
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

const std::vector<MultibandLimiterProcessor::FactoryPreset>& MultibandLimiterProcessor::factoryPresets()
{
    // input dB, thresholds L/LM/HM/H dBFS, releases ms, ceiling dBFS, final release ms, link %
    struct P { const char* name; float in, t[4], r[4], ce, fr, li; };
    static const P list[] = {
        { "Init",              0, { 0, 0, 0, 0 },      { 120, 80, 50, 30 },  -0.3f, 50,  100 },
        { "Transparent Master",3, { -1, -1, -1, -1 },  { 200, 150, 100, 80 }, -0.3f, 120, 100 },
        { "Loud Master",       8, { -2, -1, -1, -2 },  { 150, 100, 60, 40 },  -0.3f, 60,  100 },
        { "Tame Low End",      4, { -6, 0, 0, 0 },     { 250, 80, 50, 30 },   -0.5f, 80,  100 },
        { "Soft Top",          4, { 0, 0, -3, -5 },    { 120, 80, 40, 25 },   -0.5f, 50,  100 },
        { "Drum Bus Peaks",    6, { -3, -2, -3, -4 },  { 60, 40, 30, 20 },    -1.0f, 30,  80 },
        { "Wide Stereo",       4, { -1, -1, -1, -1 },  { 150, 100, 60, 40 },  -0.3f, 80,  50 },
        { "Streaming -1 dBFS", 6, { -1, -1, -1, -1 },  { 150, 100, 60, 40 },  -1.0f, 80,  100 },
    };
    static const std::vector<FactoryPreset> presets = []
    {
        std::vector<FactoryPreset> v;
        for (const auto& p : list)
        {
            std::vector<std::pair<String, float>> vals { { "input", p.in }, { "ceiling", p.ce }, { "frel", p.fr }, { "link", p.li } };
            for (int k = 0; k < 4; ++k) { vals.push_back ({ "t" + String (k + 1), p.t[k] }); vals.push_back ({ "r" + String (k + 1), p.r[k] }); }
            v.push_back ({ p.name, vals });
        }
        return v;
    }();
    return presets;
}

void MultibandLimiterProcessor::applyFactoryPreset (int index)
{
    const auto& list = factoryPresets();
    if (index < 0 || index >= (int) list.size()) return;
    for (const auto& [id, value] : list[(size_t) index].values)
        if (auto* p = state.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void MultibandLimiterProcessor::getStateInformation (MemoryBlock& destData)
{
    auto s = state.copyState();
    s.setProperty ("formatVersion", 1, nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, destData);
}

void MultibandLimiterProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (state.state.getType()))
            state.replaceState (ValueTree::fromXml (*xml));
}

AudioProcessorEditor* MultibandLimiterProcessor::createEditor() { return new MultibandLimiterEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new MultibandLimiterProcessor(); }
