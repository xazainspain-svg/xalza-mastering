#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;
using xaza::prl::Params; using xaza::prl::BandType; using xaza::prl::numBands;

namespace
{
const char* bandNames[numBands] = { "Band 1", "Band 2", "Band 3", "Band 4" };
const float defaultFreqs[numBands] = { 60.0f, 400.0f, 3000.0f, 12000.0f };
const int defaultTypes[numBands] = { 1, 0, 0, 2 };
}

AudioProcessorValueTreeState::ParameterLayout ParallelEqProcessor::createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout l;
    auto num = [] (const String& id, const String& name, NormalisableRange<float> r, float def, const String& unit, int decimals)
    {
        return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def,
                   AudioParameterFloatAttributes().withLabel (unit)
                       .withStringFromValueFunction ([unit, decimals] (float v, int) { return String (v, decimals) + (unit.isEmpty() ? "" : " " + unit); }));
    };
    for (int b = 0; b < numBands; ++b)
    {
        const String n = String (bandNames[b]) + " ";
        NormalisableRange<float> fr (10.0f, 20000.0f, 0.1f); fr.setSkewForCentre (632.0f);
        NormalisableRange<float> qr (0.2f, 10.0f, 0.001f); qr.setSkewForCentre (1.0f);
        l.add (std::make_unique<AudioParameterBool> (ParameterID { bandId (b, "On"), 1 }, n + "On", true));
        l.add (std::make_unique<AudioParameterChoice> (ParameterID { bandId (b, "Type"), 1 }, n + "Type", typeNames(), defaultTypes[b]));
        l.add (num (bandId (b, "Gain"), n + "Gain", NormalisableRange<float> (-20.0f, 20.0f, 0.01f), 0.0f, "dB", 2));
        l.add (num (bandId (b, "Freq"), n + "Freq", fr, defaultFreqs[b], "Hz", 1));
        l.add (num (bandId (b, "Q"), n + "Q", qr, 0.7f, "", 2));
    }
    NormalisableRange<float> hr (10.0f, 1000.0f, 0.1f); hr.setSkewForCentre (60.0f);
    NormalisableRange<float> lr (2000.0f, 40000.0f, 1.0f); lr.setSkewForCentre (12000.0f);
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "hpOn", 1 }, "High-Pass On", false));
    l.add (num ("hpFreq", "High-Pass Freq", hr, 20.0f, "Hz", 1));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "lpOn", 1 }, "Low-Pass On", false));
    l.add (num ("lpFreq", "Low-Pass Freq", lr, 22000.0f, "Hz", 0));
    l.add (num ("output", "Output", NormalisableRange<float> (-20.0f, 20.0f, 0.01f), 0.0f, "dB", 1));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "bypass", 1 }, "Bypass", false));
    return l;
}

ParallelEqProcessor::ParallelEqProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "XazaParallelEQ", createLayout())
{
    bypassParam = dynamic_cast<AudioParameterBool*> (state.getParameter ("bypass"));
}

bool ParallelEqProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo()) return false;
    return layouts.getMainInputChannelSet() == out;
}

Params ParallelEqProcessor::readParams() const
{
    auto v = [this] (const String& id) { return state.getRawParameterValue (id)->load(); };
    Params p;
    for (int b = 0; b < numBands; ++b)
    {
        auto& d = p.bands[(size_t) b];
        d.on = v (bandId (b, "On")) > 0.5f;
        d.type = (BandType) jlimit (0, 2, (int) v (bandId (b, "Type")));
        d.gainDb = v (bandId (b, "Gain"));
        d.freq = v (bandId (b, "Freq"));
        d.q = v (bandId (b, "Q"));
    }
    p.hpOn = v ("hpOn") > 0.5f; p.hpFreq = v ("hpFreq");
    p.lpOn = v ("lpOn") > 0.5f; p.lpFreq = v ("lpFreq");
    p.outputDb = v ("output");
    return p;
}

void ParallelEqProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, jmax (16, samplesPerBlock), jmax (1, getTotalNumOutputChannels()));
    engine.snapParams (readParams());
    setLatencySamples (0);
    bypassMix.prepare (sampleRate, 0.02, bypassParam->get() ? 1.0 : 0.0);
    for (auto& d : dryScratch) d.assign ((size_t) jmax (16, samplesPerBlock), 0.0f);
}

void ParallelEqProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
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

const std::vector<ParallelEqProcessor::FactoryPreset>& ParallelEqProcessor::factoryPresets()
{
    // per band: type (0 Bell, 1 Low Shelf, 2 High Shelf), gain, freq, q
    struct B { float type, gain, freq, q; };
    struct F { float hpOn, hpFreq, lpOn, lpFreq; };
    auto pr = [] (const char* name, std::array<B, numBands> bands, F f = { 0, 20, 0, 22000 }, float out = 0.0f)
    {
        FactoryPreset fp { name, { { "output", out }, { "hpOn", f.hpOn }, { "hpFreq", f.hpFreq }, { "lpOn", f.lpOn }, { "lpFreq", f.lpFreq } } };
        for (int b = 0; b < numBands; ++b)
        {
            const auto& d = bands[(size_t) b];
            for (auto [id, v] : std::initializer_list<std::pair<const char*, float>> { { "On", 1.0f }, { "Type", d.type }, { "Gain", d.gain }, { "Freq", d.freq }, { "Q", d.q } })
                fp.values.push_back ({ bandId (b, id), v });
        }
        return fp;
    };
    const B b1 { 1, 0, 60, 0.7f }, b2 { 0, 0, 400, 0.7f }, b3 { 0, 0, 3000, 0.7f }, b4 { 2, 0, 12000, 0.7f };
    static const std::vector<FactoryPreset> presets {
        pr ("Init", { b1, b2, b3, b4 }),
        pr ("Gentle Master Lift", { B { 1, 1.5f, 50, 0.7f }, B { 0, -0.8f, 300, 0.5f }, B { 0, 0.8f, 4000, 0.5f }, B { 2, 1.5f, 16000, 0.7f } }, F { 1, 18, 0, 22000 }),
        pr ("Resonant Low Shelf", { B { 1, 2.5f, 45, 1.6f }, b2, b3, b4 }, F { 1, 16, 0, 22000 }),
        pr ("Interactive Mid Boost", { b1, B { 0, 2.0f, 900, 0.8f }, B { 0, 2.0f, 1800, 0.8f }, b4 }),
        pr ("Boost + Cut Same Area", { B { 1, 3.0f, 80, 0.7f }, B { 0, -2.5f, 140, 1.2f }, b3, b4 }),
        pr ("Air (40 k Shelf)", { b1, b2, b3, B { 2, 2.5f, 18000, 0.6f } }),
        pr ("Low-Mid Clean-Up", { b1, B { 0, -2.0f, 250, 0.9f }, B { 0, -1.0f, 500, 0.9f }, b4 }, F { 1, 25, 0, 22000 }),
        pr ("Vinyl-Safe Filters", { b1, b2, b3, b4 }, F { 1, 30, 1, 16000 }),
    };
    return presets;
}

void ParallelEqProcessor::applyFactoryPreset (int index)
{
    const auto& list = factoryPresets();
    if (index < 0 || index >= (int) list.size()) return;
    for (const auto& [id, value] : list[(size_t) index].values)
        if (auto* p = state.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void ParallelEqProcessor::getStateInformation (MemoryBlock& destData)
{
    auto s = state.copyState();
    s.setProperty ("formatVersion", 1, nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, destData);
}

void ParallelEqProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (state.state.getType()))
            state.replaceState (ValueTree::fromXml (*xml));
}

AudioProcessorEditor* ParallelEqProcessor::createEditor() { return new ParallelEqEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ParallelEqProcessor(); }
