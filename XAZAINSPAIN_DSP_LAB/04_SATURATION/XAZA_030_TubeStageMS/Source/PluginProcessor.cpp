#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;
using xaza::tvm::Params;

AudioProcessorValueTreeState::ParameterLayout TubeStageProcessor::createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout l;
    auto num = [] (const String& id, const String& name, NormalisableRange<float> r, float def, const String& unit, int decimals)
    {
        return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def,
                   AudioParameterFloatAttributes().withLabel (unit)
                       .withStringFromValueFunction ([unit, decimals] (float v, int) { return String (v, decimals) + (unit.isEmpty() ? "" : " " + unit); }));
    };
    l.add (num ("triode", "Triode Drive", NormalisableRange<float> (0.0f, 24.0f, 0.01f), 6.0f, "dB", 1));
    l.add (num ("bias", "Bias", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 30.0f, "%", 0));
    l.add (num ("pentode", "Pentode Drive", NormalisableRange<float> (0.0f, 24.0f, 0.01f), 0.0f, "dB", 1));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "mode", 1 }, "Mode", StringArray { "Stereo", "Mid/Side" }, 0));
    l.add (num ("mixMid", "Mix Mid", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f, "%", 0));
    l.add (num ("mixSide", "Mix Side", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f, "%", 0));
    l.add (num ("output", "Output", NormalisableRange<float> (-12.0f, 12.0f, 0.01f), 0.0f, "dB", 1));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "bypass", 1 }, "Bypass", false));
    return l;
}

TubeStageProcessor::TubeStageProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "XazaTubeStageMS", createLayout())
{
    bypassParam = dynamic_cast<AudioParameterBool*> (state.getParameter ("bypass"));
}

bool TubeStageProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo()) return false;
    return layouts.getMainInputChannelSet() == out;
}

Params TubeStageProcessor::readParams() const
{
    auto v = [this] (const String& id) { return state.getRawParameterValue (id)->load(); };
    Params p;
    p.triodeDb = v ("triode"); p.bias = v ("bias") / 100.0; p.pentodeDb = v ("pentode");
    p.mode = (xaza::tvm::Mode) jlimit (0, 1, (int) v ("mode"));
    p.mixMid = v ("mixMid") / 100.0; p.mixSide = v ("mixSide") / 100.0;
    p.outputDb = v ("output");
    return p;
}

void TubeStageProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, jmax (16, samplesPerBlock), jmax (1, getTotalNumOutputChannels()));
    engine.snapParams (readParams());
    setLatencySamples (engine.latency());
    bypassDelay.prepare (2, engine.latency()); bypassDelay.setDelay (engine.latency());
    bypassMix.prepare (sampleRate, 0.02, bypassParam->get() ? 1.0 : 0.0);
    for (auto& d : dryScratch) d.assign ((size_t) jmax (16, samplesPerBlock), 0.0f);
}

void TubeStageProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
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

const std::vector<TubeStageProcessor::FactoryPreset>& TubeStageProcessor::factoryPresets()
{
    // triode dB, bias %, pentode dB, mode (0 St, 1 M/S), mix mid %, mix side %, output dB
    struct P { const char* name; float tri, bias, pen, mode, mm, ms, out; };
    static const P list[] = {
        { "Init",                 6, 30, 0,  0, 100, 100, 0 },
        { "Subtle Warmth",        4, 40, 0,  0, 100, 100, 0 },
        { "Triode Push",          12, 50, 0, 0, 100, 100, -0.5f },
        { "Pentode Edge",         0, 0, 10,  0, 100, 100, 0 },
        { "Both Stages Glue",     8, 30, 6,  0, 70,  70,  0 },
        { "Mid Weight, Side Clean", 10, 40, 4, 1, 100, 0, 0 },
        { "Side Excite",          6, 20, 8,  1, 0,   80,  0 },
        { "Parallel Drive",       18, 50, 12, 0, 35, 35,  0 },
    };
    static const std::vector<FactoryPreset> presets = []
    {
        std::vector<FactoryPreset> v;
        for (const auto& p : list)
            v.push_back ({ p.name, { { "triode", p.tri }, { "bias", p.bias }, { "pentode", p.pen }, { "mode", p.mode }, { "mixMid", p.mm }, { "mixSide", p.ms }, { "output", p.out } } });
        return v;
    }();
    return presets;
}

void TubeStageProcessor::applyFactoryPreset (int index)
{
    const auto& list = factoryPresets();
    if (index < 0 || index >= (int) list.size()) return;
    for (const auto& [id, value] : list[(size_t) index].values)
        if (auto* p = state.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void TubeStageProcessor::getStateInformation (MemoryBlock& destData)
{
    auto s = state.copyState();
    s.setProperty ("formatVersion", 1, nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, destData);
}

void TubeStageProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (state.state.getType()))
            state.replaceState (ValueTree::fromXml (*xml));
}

AudioProcessorEditor* TubeStageProcessor::createEditor() { return new TubeStageEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new TubeStageProcessor(); }
