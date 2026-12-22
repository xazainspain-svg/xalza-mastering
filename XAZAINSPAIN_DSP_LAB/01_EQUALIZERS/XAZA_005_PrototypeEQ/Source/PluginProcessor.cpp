#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;
using xaza::pte::Params; using xaza::pte::BandType; using xaza::pte::Proto; using xaza::pte::Route; using xaza::pte::numBands;

namespace
{
const float defaultFreqs[numBands] = { 30.0f, 100.0f, 250.0f, 800.0f, 2500.0f, 6000.0f, 12000.0f, 18000.0f };
const int defaultTypes[numBands] = { 3, 1, 0, 0, 0, 0, 2, 4 };   // Low Cut, Low Shelf, Bell x4, High Shelf, High Cut
}

AudioProcessorValueTreeState::ParameterLayout PrototypeEqProcessor::createLayout()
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
        l.add (std::make_unique<AudioParameterChoice> (ParameterID { bandId (b, "Type"), 1 }, n + "Type", typeNames(), defaultTypes[b]));
        l.add (num (bandId (b, "Freq"), n + "Freq", fr, defaultFreqs[b], "Hz", 1));
        l.add (num (bandId (b, "Gain"), n + "Gain", NormalisableRange<float> (-24.0f, 24.0f, 0.01f), 0.0f, "dB", 2));
        l.add (num (bandId (b, "Q"), n + "Q", qr, 0.707f, "", 3));
        l.add (std::make_unique<AudioParameterChoice> (ParameterID { bandId (b, "Order"), 1 }, n + "Order",
                   StringArray { "6 dB/oct", "12 dB/oct", "18 dB/oct", "24 dB/oct", "30 dB/oct", "36 dB/oct", "42 dB/oct", "48 dB/oct" }, 3));
        l.add (std::make_unique<AudioParameterChoice> (ParameterID { bandId (b, "Proto"), 1 }, n + "Prototype", protoNames(), 0));
        l.add (std::make_unique<AudioParameterChoice> (ParameterID { bandId (b, "Route"), 1 }, n + "Route", routeNames(), 0));
    }
    l.add (num ("output", "Output", NormalisableRange<float> (-24.0f, 24.0f, 0.01f), 0.0f, "dB", 1));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "bypass", 1 }, "Bypass", false));
    return l;
}

PrototypeEqProcessor::PrototypeEqProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "XazaPrototypeEQ", createLayout())
{
    bypassParam = dynamic_cast<AudioParameterBool*> (state.getParameter ("bypass"));
}

bool PrototypeEqProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo()) return false;
    return layouts.getMainInputChannelSet() == out;
}

Params PrototypeEqProcessor::readParams() const
{
    auto v = [this] (const String& id) { return state.getRawParameterValue (id)->load(); };
    Params p;
    for (int b = 0; b < numBands; ++b)
    {
        auto& d = p.bands[(size_t) b];
        d.on = v (bandId (b, "On")) > 0.5f;
        d.type = (BandType) jlimit (0, 8, (int) v (bandId (b, "Type")));
        d.freq = v (bandId (b, "Freq"));
        d.gainDb = v (bandId (b, "Gain"));
        d.q = v (bandId (b, "Q"));
        d.order = jlimit (1, 8, (int) v (bandId (b, "Order")) + 1);
        d.proto = (Proto) jlimit (0, 3, (int) v (bandId (b, "Proto")));
        d.route = (Route) jlimit (0, 4, (int) v (bandId (b, "Route")));
    }
    p.outputDb = v ("output");
    return p;
}

void PrototypeEqProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, jmax (16, samplesPerBlock), jmax (1, getTotalNumOutputChannels()));
    engine.snapParams (readParams());
    setLatencySamples (0);
    bypassMix.prepare (sampleRate, 0.02, bypassParam->get() ? 1.0 : 0.0);
    for (auto& d : dryScratch) d.assign ((size_t) jmax (16, samplesPerBlock), 0.0f);
}

void PrototypeEqProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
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

const std::vector<PrototypeEqProcessor::FactoryPreset>& PrototypeEqProcessor::factoryPresets()
{
    // type: 0 Bell, 1 Low Shelf, 2 High Shelf, 3 Low Cut, 4 High Cut, 5 Band Pass, 6 Notch, 7 Tilt, 8 All Pass
    // order index: 0 = 6 dB/oct ... 7 = 48 dB/oct; proto: 0 Butterworth, 1 Bessel, 2 Chebyshev, 3 Linkwitz-Riley
    // route: 0 Stereo, 1 Left, 2 Right, 3 Mid, 4 Side
    struct B { int band; float on, type, freq, gain, q, order, proto, route; };
    auto pr = [] (const char* name, std::vector<B> bands, float out = 0.0f)
    {
        FactoryPreset fp { name, { { "output", out } } };
        for (int b = 0; b < numBands; ++b)
        {
            B d { b, 0, (float) defaultTypes[b], defaultFreqs[b], 0, 0.707f, 3, 0, 0 };
            for (const auto& x : bands) if (x.band == b) d = x;
            for (auto [id, v] : std::initializer_list<std::pair<const char*, float>> { { "On", d.on }, { "Type", d.type }, { "Freq", d.freq }, { "Gain", d.gain },
                     { "Q", d.q }, { "Order", d.order }, { "Proto", d.proto }, { "Route", d.route } })
                fp.values.push_back ({ bandId (b, id), v });
        }
        return fp;
    };
    static const std::vector<FactoryPreset> presets {
        pr ("Init", {}),
        pr ("Bessel Subsonic 20 Hz", { { 0, 1, 3, 20, 0, 0.707f, 3, 1, 0 } }),
        pr ("Steep Clean Low Cut", { { 0, 1, 3, 28, 0, 0.707f, 7, 0, 0 } }),
        pr ("Side Bass Mono-ize (LR 24)", { { 0, 1, 3, 150, 0, 0.707f, 3, 3, 4 } }),
        pr ("Gentle Tilt Brighter", { { 1, 1, 7, 900, 1.5f, 0.707f, 3, 0, 0 } }),
        pr ("Air Shelf 6 dB/oct", { { 6, 1, 2, 9000, 1.5f, 0.707f, 0, 0, 0 } }),
        pr ("Hum Notches 50 / 100", { { 2, 1, 6, 50, 0, 12.0f, 3, 0, 0 }, { 3, 1, 6, 100, 0, 12.0f, 3, 0, 0 } }),
        pr ("Master Polish", { { 0, 1, 3, 22, 0, 0.707f, 2, 1, 0 }, { 1, 1, 1, 90, 0.8f, 0.707f, 0, 0, 0 }, { 3, 1, 0, 350, -1.0f, 0.9f, 3, 0, 3 },
                               { 5, 1, 0, 3200, 0.7f, 0.8f, 3, 0, 4 }, { 6, 1, 2, 11000, 1.0f, 0.6f, 1, 0, 0 }, { 7, 1, 4, 21000, 0, 0.707f, 1, 1, 0 } }),
    };
    return presets;
}

void PrototypeEqProcessor::applyFactoryPreset (int index)
{
    const auto& list = factoryPresets();
    if (index < 0 || index >= (int) list.size()) return;
    for (const auto& [id, value] : list[(size_t) index].values)
        if (auto* p = state.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void PrototypeEqProcessor::getStateInformation (MemoryBlock& destData)
{
    auto s = state.copyState();
    s.setProperty ("formatVersion", 1, nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, destData);
}

void PrototypeEqProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (state.state.getType()))
            state.replaceState (ValueTree::fromXml (*xml));
}

AudioProcessorEditor* PrototypeEqProcessor::createEditor() { return new PrototypeEqEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new PrototypeEqProcessor(); }
