#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;
using xaza::phq::Params; using xaza::phq::BandType; using xaza::phq::Route; using xaza::phq::Mode; using xaza::phq::numBands;

namespace
{
const float defaultFreqs[numBands] = { 30.0f, 120.0f, 500.0f, 2000.0f, 6000.0f, 16000.0f };
const int defaultTypes[numBands] = { 3, 1, 0, 0, 2, 4 };
}

AudioProcessorValueTreeState::ParameterLayout PhaseEqProcessor::createLayout()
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
        const String n = "Band " + String (b + 1) + " ";
        NormalisableRange<float> fr (10.0f, 30000.0f, 0.1f); fr.setSkewForCentre (1000.0f);
        NormalisableRange<float> qr (0.1f, 30.0f, 0.001f); qr.setSkewForCentre (1.0f);
        l.add (std::make_unique<AudioParameterBool> (ParameterID { bandId (b, "On"), 1 }, n + "On", false));
        l.add (std::make_unique<AudioParameterChoice> (ParameterID { bandId (b, "Type"), 1 }, n + "Type",
                   StringArray { "Bell", "Low Shelf", "High Shelf", "Low Cut", "High Cut", "Notch" }, defaultTypes[b]));
        l.add (num (bandId (b, "Freq"), n + "Freq", fr, defaultFreqs[b], "Hz", 1));
        l.add (num (bandId (b, "Gain"), n + "Gain", NormalisableRange<float> (-24.0f, 24.0f, 0.01f), 0.0f, "dB", 2));
        l.add (num (bandId (b, "Q"), n + "Q", qr, 0.707f, "", 3));
        l.add (std::make_unique<AudioParameterChoice> (ParameterID { bandId (b, "Slope"), 1 }, n + "Slope", StringArray { "12 dB/oct", "24 dB/oct", "36 dB/oct", "48 dB/oct" }, 1));
        l.add (std::make_unique<AudioParameterChoice> (ParameterID { bandId (b, "Route"), 1 }, n + "Route", StringArray { "Stereo", "Mid", "Side" }, 0));
    }
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "mode", 1 }, "Phase Mode", StringArray { "Minimum", "Linear", "Mixed" }, 0));
    l.add (num ("blend", "Phase Blend", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 50.0f, "%", 0));
    l.add (num ("output", "Output", NormalisableRange<float> (-24.0f, 24.0f, 0.01f), 0.0f, "dB", 1));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "bypass", 1 }, "Bypass", false));
    return l;
}

PhaseEqProcessor::PhaseEqProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "XazaPhaseEQ", createLayout())
{
    bypassParam = dynamic_cast<AudioParameterBool*> (state.getParameter ("bypass"));
}

bool PhaseEqProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo()) return false;
    return layouts.getMainInputChannelSet() == out;
}

Params PhaseEqProcessor::readParams() const
{
    auto v = [this] (const String& id) { return state.getRawParameterValue (id)->load(); };
    Params p;
    for (int b = 0; b < numBands; ++b)
    {
        auto& d = p.bands[(size_t) b];
        d.on = v (bandId (b, "On")) > 0.5f;
        d.type = (BandType) jlimit (0, 5, (int) v (bandId (b, "Type")));
        d.freq = v (bandId (b, "Freq"));
        d.gainDb = v (bandId (b, "Gain"));
        d.q = v (bandId (b, "Q"));
        d.slope = jlimit (0, 3, (int) v (bandId (b, "Slope")));
        d.route = (Route) jlimit (0, 2, (int) v (bandId (b, "Route")));
    }
    p.mode = (Mode) jlimit (0, 2, (int) v ("mode"));
    p.blend = v ("blend") * 0.01;
    p.outputDb = v ("output");
    return p;
}

void PhaseEqProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    const int chans = jmax (1, getTotalNumOutputChannels());
    engine.prepare (sampleRate, jmax (16, samplesPerBlock), chans);
    engine.snapParams (readParams());
    setLatencySamples (engine.latency());
    bypassDelay.prepare (2, engine.maxLatency());
    bypassDelay.setDelay (engine.latency());
    bypassMix.prepare (sampleRate, 0.02, bypassParam->get() ? 1.0 : 0.0);
    for (auto& d : dryScratch) d.assign ((size_t) jmax (16, samplesPerBlock), 0.0f);
}

void PhaseEqProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    const xazaui::VisualTap::Block visualBlock (visualTap, buffer);
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples(), chans = jmin (2, buffer.getNumChannels());
    for (int c = getTotalNumInputChannels(); c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, n);
    if (n == 0) return;

    engine.setParams (readParams());
    if (engine.latency() != getLatencySamples())   // phase mode changed: report the new latency
    {
        setLatencySamples (engine.latency());
        bypassDelay.setDelay (engine.latency());
    }

    bypassMix.setTarget (bypassParam->get() ? 1.0 : 0.0);
    const bool bypassActive = bypassMix.isSmoothing() || bypassMix.getCurrent() > 0.0;
    if ((int) dryScratch[0].size() < n)
        for (auto& d : dryScratch) d.resize ((size_t) n);   // only if the host exceeds the announced block size
    for (int c = 0; c < chans; ++c)   // dry path delayed by the engine latency (always run, so the line stays current)
    {
        const float* src = buffer.getReadPointer (c);
        for (int i = 0; i < n; ++i) dryScratch[(size_t) c][(size_t) i] = bypassDelay.process (c, src[i]);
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

const std::vector<PhaseEqProcessor::FactoryPreset>& PhaseEqProcessor::factoryPresets()
{
    struct B { int band; float on, type, freq, gain, q, slope, route; };
    auto pr = [] (const char* name, float mode, float blend, float out, std::vector<B> bands)
    {
        FactoryPreset fp { name, { { "mode", mode }, { "blend", blend }, { "output", out } } };
        for (int b = 0; b < numBands; ++b)
        {
            B d { b, 0, (float) defaultTypes[b], defaultFreqs[b], 0, 0.707f, 1, 0 };
            for (const auto& x : bands) if (x.band == b) d = x;
            for (auto [id, v] : std::initializer_list<std::pair<const char*, float>> { { "On", d.on }, { "Type", d.type }, { "Freq", d.freq }, { "Gain", d.gain }, { "Q", d.q }, { "Slope", d.slope }, { "Route", d.route } })
                fp.values.push_back ({ bandId (b, id), v });
        }
        return fp;
    };
    // type: 0 Bell, 1 Low Shelf, 2 High Shelf, 3 Low Cut, 4 High Cut, 5 Notch; route 0 Stereo, 1 Mid, 2 Side
    static const std::vector<FactoryPreset> presets {
        pr ("Init", 0, 50, 0, {}),
        pr ("Master Polish (Linear)", 1, 50, 0, { { 0, 1, 3, 25, 0, 0.707f, 1, 0 }, { 1, 1, 1, 90, 1.0f, 0.7f, 1, 0 }, { 3, 1, 0, 3200, -1.0f, 1.2f, 1, 0 }, { 4, 1, 2, 11000, 1.5f, 0.7f, 1, 0 } }),
        pr ("Low End Tighten (Mixed)", 2, 60, 0, { { 0, 1, 3, 32, 0, 0.707f, 2, 0 }, { 1, 1, 0, 60, 1.5f, 1.4f, 1, 0 }, { 2, 1, 0, 260, -2.0f, 1.5f, 1, 0 } }),
        pr ("Side Low Cut (M/S)", 1, 50, 0, { { 0, 1, 3, 150, 0, 0.707f, 1, 2 }, { 4, 1, 2, 9000, 2.0f, 0.7f, 1, 2 } }),
        pr ("Mid Presence", 0, 50, 0, { { 3, 1, 0, 2500, 1.5f, 0.9f, 1, 1 }, { 2, 1, 0, 400, -1.0f, 1.2f, 1, 1 } }),
        pr ("Air Shelf", 1, 50, 0, { { 4, 1, 2, 12000, 2.5f, 0.6f, 1, 0 } }),
        pr ("Mud Cut", 2, 40, 0, { { 2, 1, 0, 300, -3.0f, 1.8f, 1, 0 } }),
        pr ("Hum Notch 50/100", 0, 50, 0, { { 1, 1, 5, 50, 0, 8.0f, 1, 0 }, { 2, 1, 5, 100, 0, 8.0f, 1, 0 } }),
    };
    return presets;
}

void PhaseEqProcessor::applyFactoryPreset (int index)
{
    const auto& list = factoryPresets();
    if (index < 0 || index >= (int) list.size()) return;
    for (const auto& [id, value] : list[(size_t) index].values)
        if (auto* p = state.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void PhaseEqProcessor::getStateInformation (MemoryBlock& destData)
{
    auto s = state.copyState();
    s.setProperty ("formatVersion", 1, nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, destData);
}

void PhaseEqProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (state.state.getType()))
            state.replaceState (ValueTree::fromXml (*xml));
}

AudioProcessorEditor* PhaseEqProcessor::createEditor() { return new PhaseEqEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new PhaseEqProcessor(); }
