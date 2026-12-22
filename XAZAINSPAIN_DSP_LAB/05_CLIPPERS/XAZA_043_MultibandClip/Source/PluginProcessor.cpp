#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;
using xaza::mbc::Params;

AudioProcessorValueTreeState::ParameterLayout MultibandClipProcessor::createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout l;
    auto num = [] (const String& id, const String& name, NormalisableRange<float> r, float def, const String& unit, int decimals)
    {
        return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def,
                   AudioParameterFloatAttributes().withLabel (unit)
                       .withStringFromValueFunction ([unit, decimals] (float v, int) { return String (v, decimals) + (unit.isEmpty() ? "" : " " + unit); }));
    };
    l.add (num ("input", "Input", NormalisableRange<float> (0.0f, 18.0f, 0.01f), 0.0f, "dB", 1));
    NormalisableRange<float> xl (40.0f, 500.0f, 1.0f); xl.setSkewForCentre (150.0f);
    NormalisableRange<float> xh (1000.0f, 8000.0f, 1.0f); xh.setSkewForCentre (2500.0f);
    l.add (num ("xoLow", "Crossover Low", xl, 150.0f, "Hz", 0));
    l.add (num ("xoHigh", "Crossover High", xh, 2500.0f, "Hz", 0));
    const char* bn[] = { "Low", "Mid", "High" };
    for (int k = 0; k < xaza::mbc::numBands; ++k)
    {
        const String n (k + 1);
        l.add (num ("d" + n, String (bn[k]) + " Drive", NormalisableRange<float> (0.0f, 12.0f, 0.01f), 0.0f, "dB", 1));
        l.add (num ("c" + n, String (bn[k]) + " Ceiling", NormalisableRange<float> (-12.0f, 0.0f, 0.01f), 0.0f, "dB", 1));
    }
    l.add (num ("knee", "Knee", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 50.0f, "%", 0));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "final", 1 }, "Final Clip", StringArray { "Off", "On" }, 1));
    l.add (num ("finalCeiling", "Final Ceiling", NormalisableRange<float> (-12.0f, 0.0f, 0.01f), 0.0f, "dBFS", 1));
    l.add (num ("output", "Output", NormalisableRange<float> (-12.0f, 12.0f, 0.01f), 0.0f, "dB", 1));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "bypass", 1 }, "Bypass", false));
    return l;
}

MultibandClipProcessor::MultibandClipProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "XazaMultibandClip", createLayout())
{
    bypassParam = dynamic_cast<AudioParameterBool*> (state.getParameter ("bypass"));
}

bool MultibandClipProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo()) return false;
    return layouts.getMainInputChannelSet() == out;
}

Params MultibandClipProcessor::readParams() const
{
    auto v = [this] (const String& id) { return state.getRawParameterValue (id)->load(); };
    Params p;
    p.inputDb = v ("input"); p.xoLowHz = v ("xoLow"); p.xoHighHz = v ("xoHigh");
    for (int k = 0; k < xaza::mbc::numBands; ++k)
    {
        p.driveDb[(size_t) k] = v ("d" + String (k + 1));
        p.ceilingDb[(size_t) k] = v ("c" + String (k + 1));
    }
    p.knee = v ("knee") / 100.0; p.finalClip = v ("final") > 0.5f; p.finalCeilingDb = v ("finalCeiling");
    p.outputDb = v ("output");
    return p;
}

void MultibandClipProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, jmax (16, samplesPerBlock), jmax (1, getTotalNumOutputChannels()));
    engine.snapParams (readParams());
    setLatencySamples (engine.latency());
    bypassDelay.prepare (2, engine.latency()); bypassDelay.setDelay (engine.latency());
    bypassMix.prepare (sampleRate, 0.02, bypassParam->get() ? 1.0 : 0.0);
    for (auto& d : dryScratch) d.assign ((size_t) jmax (16, samplesPerBlock), 0.0f);
}

void MultibandClipProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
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

const std::vector<MultibandClipProcessor::FactoryPreset>& MultibandClipProcessor::factoryPresets()
{
    // input dB, xo low, xo high, drive L/M/H dB, ceiling L/M/H dB, knee %, final (0/1), final ceiling dBFS, output dB
    struct P { const char* name; float in, xl, xh, d[3], c[3], kn, fi, fc, out; };
    static const P list[] = {
        { "Init",             0, 150, 2500, { 0, 0, 0 }, { 0, 0, 0 },     50, 1, 0,    0 },
        { "Master Loud",      6, 120, 3000, { 3, 2, 1 }, { 0, 0, 0 },     50, 1, -0.3f, 0 },
        { "Tight Low End",    3, 150, 2500, { 6, 0, 0 }, { -3, 0, 0 },    40, 1, 0,    0 },
        { "Soft Highs",       3, 150, 4000, { 0, 0, 3 }, { 0, 0, -4 },    80, 1, 0,    0 },
        { "Drum Bus Smash",   9, 200, 2500, { 4, 6, 3 }, { -2, -1, -3 },  30, 1, -1,   0 },
        { "Bass Guard",       0, 100, 2500, { 6, 0, 0 }, { -6, 0, 0 },    60, 0, 0,    0 },
        { "Vocal Peaks",      3, 250, 5000, { 0, 4, 2 }, { 0, -2, -3 },   70, 1, 0,    0 },
        { "Final Only",       6, 150, 2500, { 0, 0, 0 }, { 0, 0, 0 },     50, 1, -1,   0 },
    };
    static const std::vector<FactoryPreset> presets = []
    {
        std::vector<FactoryPreset> v;
        for (const auto& p : list)
        {
            std::vector<std::pair<String, float>> vals { { "input", p.in }, { "xoLow", p.xl }, { "xoHigh", p.xh }, { "knee", p.kn }, { "final", p.fi }, { "finalCeiling", p.fc }, { "output", p.out } };
            for (int k = 0; k < 3; ++k) { vals.push_back ({ "d" + String (k + 1), p.d[k] }); vals.push_back ({ "c" + String (k + 1), p.c[k] }); }
            v.push_back ({ p.name, vals });
        }
        return v;
    }();
    return presets;
}

void MultibandClipProcessor::applyFactoryPreset (int index)
{
    const auto& list = factoryPresets();
    if (index < 0 || index >= (int) list.size()) return;
    for (const auto& [id, value] : list[(size_t) index].values)
        if (auto* p = state.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void MultibandClipProcessor::getStateInformation (MemoryBlock& destData)
{
    auto s = state.copyState();
    s.setProperty ("formatVersion", 1, nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, destData);
}

void MultibandClipProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (state.state.getType()))
            state.replaceState (ValueTree::fromXml (*xml));
}

AudioProcessorEditor* MultibandClipProcessor::createEditor() { return new MultibandClipEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new MultibandClipProcessor(); }
