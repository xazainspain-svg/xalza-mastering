#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;
using xaza::pgm::Params;

AudioProcessorValueTreeState::ParameterLayout ProgramEqProcessor::createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout l;
    auto num = [] (const String& id, const String& name, NormalisableRange<float> r, float def, const String& unit, int decimals)
    {
        return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def,
                   AudioParameterFloatAttributes().withLabel (unit)
                       .withStringFromValueFunction ([unit, decimals] (float v, int) { return String (v, decimals) + (unit.isEmpty() ? "" : " " + unit); }));
    };
    auto knob = [&num] (const String& id, const String& name) { return num (id, name, NormalisableRange<float> (0.0f, 10.0f, 0.01f), 0.0f, "", 1); };
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "lowFreq", 1 }, "Low Freq", StringArray { "20 Hz", "30 Hz", "60 Hz", "100 Hz" }, 2));
    l.add (knob ("lowBoost", "Low Boost"));
    l.add (knob ("lowAtten", "Low Atten"));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "highFreq", 1 }, "High Boost Freq", StringArray { "3 kHz", "4 kHz", "5 kHz", "8 kHz", "10 kHz", "12 kHz", "16 kHz" }, 4));
    l.add (num ("bandwidth", "Bandwidth", NormalisableRange<float> (0.0f, 10.0f, 0.01f), 5.0f, "", 1));
    l.add (knob ("highBoost", "High Boost"));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "attenFreq", 1 }, "High Atten Freq", StringArray { "5 kHz", "10 kHz", "20 kHz" }, 1));
    l.add (knob ("highAtten", "High Atten"));
    l.add (num ("output", "Output", NormalisableRange<float> (-12.0f, 12.0f, 0.01f), 0.0f, "dB", 1));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "bypass", 1 }, "Bypass", false));
    return l;
}

ProgramEqProcessor::ProgramEqProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "XazaProgramEQ", createLayout())
{
    bypassParam = dynamic_cast<AudioParameterBool*> (state.getParameter ("bypass"));
}

bool ProgramEqProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo()) return false;
    return layouts.getMainInputChannelSet() == out;
}

Params ProgramEqProcessor::readParams() const
{
    auto v = [this] (const String& id) { return state.getRawParameterValue (id)->load(); };
    Params p;
    p.lowFreq = jlimit (0, 3, (int) v ("lowFreq"));
    p.lowBoost = v ("lowBoost"); p.lowAtten = v ("lowAtten");
    p.highFreq = jlimit (0, 6, (int) v ("highFreq"));
    p.bandwidth = v ("bandwidth"); p.highBoost = v ("highBoost");
    p.attenFreq = jlimit (0, 2, (int) v ("attenFreq"));
    p.highAtten = v ("highAtten");
    p.outputDb = v ("output");
    return p;
}

void ProgramEqProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, jmax (16, samplesPerBlock), jmax (1, getTotalNumOutputChannels()));
    engine.snapParams (readParams());
    setLatencySamples (0);
    bypassMix.prepare (sampleRate, 0.02, bypassParam->get() ? 1.0 : 0.0);
    for (auto& d : dryScratch) d.assign ((size_t) jmax (16, samplesPerBlock), 0.0f);
}

void ProgramEqProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    const xazaui::VisualTap::Block visualBlock (visualTap, buffer);
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples(), chans = jmin (2, buffer.getNumChannels());
    for (int c = getTotalNumInputChannels(); c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, n);
    if (n == 0) return;

    bypassMix.setTarget (bypassParam->get() ? 1.0 : 0.0);
    const bool bypassActive = bypassMix.isSmoothing() || bypassMix.getCurrent() > 0.0;
    if (bypassActive)
    {
        if ((int) dryScratch[0].size() < n)
            for (auto& d : dryScratch) d.resize ((size_t) n);   // only if the host exceeds the announced block size
        for (int c = 0; c < chans; ++c) std::copy (buffer.getReadPointer (c), buffer.getReadPointer (c) + n, dryScratch[(size_t) c].begin());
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

const std::vector<ProgramEqProcessor::FactoryPreset>& ProgramEqProcessor::factoryPresets()
{
    // lowFreq idx (20/30/60/100), lowBoost, lowAtten, highFreq idx (3k..16k), bandwidth, highBoost, attenFreq idx (5k/10k/20k), highAtten, output
    struct P { const char* name; float lf, lb, la, hf, bw, hb, af, ha, out; };
    static const P list[] = {
        { "Init",                        2, 0, 0,   4, 5, 0, 1, 0, 0 },
        { "Low Boost + Atten 60 Hz",     2, 4, 3,   4, 5, 0, 1, 0, 0 },
        { "Sub Lift 30 Hz",              1, 3, 0,   4, 5, 0, 1, 0, 0 },
        { "Kick Body 100 Hz",            3, 2.5f, 2, 4, 5, 0, 1, 0, 0 },
        { "Broad Air 12 kHz",            2, 0, 0,   5, 8, 2.5f, 1, 0, 0 },
        { "Presence 5 kHz Sharp",        2, 0, 0,   2, 2, 1.5f, 1, 0, 0 },
        { "Smooth Top (Atten 20 kHz)",   2, 0, 0,   4, 5, 0, 2, 2.5f, 0 },
        { "Classic Master Curve",        2, 3, 2,   4, 7, 2, 2, 1, -0.5f },
    };
    static const std::vector<FactoryPreset> presets = []
    {
        std::vector<FactoryPreset> v;
        for (const auto& p : list)
            v.push_back ({ p.name, { { "lowFreq", p.lf }, { "lowBoost", p.lb }, { "lowAtten", p.la }, { "highFreq", p.hf }, { "bandwidth", p.bw },
                                     { "highBoost", p.hb }, { "attenFreq", p.af }, { "highAtten", p.ha }, { "output", p.out } } });
        return v;
    }();
    return presets;
}

void ProgramEqProcessor::applyFactoryPreset (int index)
{
    const auto& list = factoryPresets();
    if (index < 0 || index >= (int) list.size()) return;
    for (const auto& [id, value] : list[(size_t) index].values)
        if (auto* p = state.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void ProgramEqProcessor::getStateInformation (MemoryBlock& destData)
{
    auto s = state.copyState();
    s.setProperty ("formatVersion", 1, nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, destData);
}

void ProgramEqProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (state.state.getType()))
            state.replaceState (ValueTree::fromXml (*xml));
}

AudioProcessorEditor* ProgramEqProcessor::createEditor() { return new ProgramEqEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ProgramEqProcessor(); }
