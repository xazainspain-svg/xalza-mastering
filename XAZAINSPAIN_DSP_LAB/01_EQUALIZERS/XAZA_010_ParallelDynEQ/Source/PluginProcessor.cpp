#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;
using xaza::pde::Params; using xaza::pde::BandType; using xaza::pde::Route; using xaza::pde::numBands;

namespace
{
const float defaultFreqs[numBands] = { 30.0f, 120.0f, 500.0f, 2000.0f, 6000.0f, 16000.0f };
const int defaultTypes[numBands] = { 3, 1, 0, 0, 2, 4 };   // Low Cut, Low Shelf, Bell, Bell, High Shelf, High Cut
}

AudioProcessorValueTreeState::ParameterLayout ParallelDynEqProcessor::createLayout()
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
                   StringArray { "Bell", "Low Shelf", "High Shelf", "Low Cut", "High Cut" }, defaultTypes[b]));
        l.add (num (bandId (b, "Freq"), n + "Freq", fr, defaultFreqs[b], "Hz", 1));
        l.add (num (bandId (b, "Gain"), n + "Gain", NormalisableRange<float> (-24.0f, 24.0f, 0.01f), 0.0f, "dB", 2));
        l.add (num (bandId (b, "Q"), n + "Q", qr, 0.707f, "", 3));
        l.add (std::make_unique<AudioParameterChoice> (ParameterID { bandId (b, "Slope"), 1 }, n + "Slope", StringArray { "12 dB/oct", "24 dB/oct", "36 dB/oct", "48 dB/oct" }, 1));
        l.add (std::make_unique<AudioParameterChoice> (ParameterID { bandId (b, "Route"), 1 }, n + "Route", StringArray { "Stereo", "Mid", "Side" }, 0));
        NormalisableRange<float> ar (0.1f, 300.0f, 0.01f); ar.setSkewForCentre (10.0f);
        NormalisableRange<float> rr (5.0f, 3000.0f, 0.1f); rr.setSkewForCentre (150.0f);
        NormalisableRange<float> rat (1.0f, 20.0f, 0.01f); rat.setSkewForCentre (3.0f);
        l.add (std::make_unique<AudioParameterBool> (ParameterID { bandId (b, "Dyn"), 1 }, n + "Dynamic", false));
        l.add (num (bandId (b, "Thr"), n + "Threshold", NormalisableRange<float> (-60.0f, 0.0f, 0.1f), -30.0f, "dB", 1));
        l.add (num (bandId (b, "Ratio"), n + "Ratio", rat, 3.0f, ":1", 1));
        l.add (num (bandId (b, "Range"), n + "Range", NormalisableRange<float> (-24.0f, 24.0f, 0.1f), -6.0f, "dB", 1));
        l.add (num (bandId (b, "Att"), n + "Attack", ar, 10.0f, "ms", 1));
        l.add (num (bandId (b, "Rel"), n + "Release", rr, 150.0f, "ms", 0));
        l.add (std::make_unique<AudioParameterBool> (ParameterID { bandId (b, "Sc"), 1 }, n + "External Sidechain", false));
        l.add (std::make_unique<AudioParameterBool> (ParameterID { bandId (b, "Solo"), 1 }, n + "Solo", false));
    }
    {
        NormalisableRange<float> ar (0.1f, 300.0f, 0.01f); ar.setSkewForCentre (10.0f);
        NormalisableRange<float> rr (5.0f, 3000.0f, 0.1f); rr.setSkewForCentre (150.0f);
        NormalisableRange<float> rat (1.0f, 20.0f, 0.01f); rat.setSkewForCentre (3.0f);
        l.add (std::make_unique<AudioParameterBool> (ParameterID { "compOn", 1 }, "Comp On", false));
        l.add (num ("compThr", "Comp Threshold", NormalisableRange<float> (-60.0f, 0.0f, 0.1f), -18.0f, "dB", 1));
        l.add (num ("compRatio", "Comp Ratio", rat, 2.0f, ":1", 1));
        l.add (num ("compAtt", "Comp Attack", ar, 10.0f, "ms", 1));
        l.add (num ("compRel", "Comp Release", rr, 150.0f, "ms", 0));
        l.add (num ("compMakeup", "Comp Makeup", NormalisableRange<float> (0.0f, 24.0f, 0.01f), 0.0f, "dB", 1));
    }
    l.add (num ("output", "Output", NormalisableRange<float> (-24.0f, 24.0f, 0.01f), 0.0f, "dB", 1));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "bypass", 1 }, "Bypass", false));
    return l;
}

ParallelDynEqProcessor::ParallelDynEqProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)
                                       .withInput ("Sidechain", AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "XazaParallelDynEQ", createLayout())
{
    bypassParam = dynamic_cast<AudioParameterBool*> (state.getParameter ("bypass"));
}

bool ParallelDynEqProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo()) return false;
    if (layouts.getMainInputChannelSet() != out) return false;
    if (layouts.inputBuses.size() > 1)
    {
        const auto sc = layouts.getChannelSet (true, 1);
        if (! sc.isDisabled() && sc != AudioChannelSet::mono() && sc != AudioChannelSet::stereo()) return false;
    }
    return true;
}

Params ParallelDynEqProcessor::readParams() const
{
    auto v = [this] (const String& id) { return state.getRawParameterValue (id)->load(); };
    Params p;
    for (int b = 0; b < numBands; ++b)
    {
        auto& d = p.bands[(size_t) b];
        d.on = v (bandId (b, "On")) > 0.5f;
        d.type = (BandType) jlimit (0, 4, (int) v (bandId (b, "Type")));
        d.freq = v (bandId (b, "Freq"));
        d.gainDb = v (bandId (b, "Gain"));
        d.q = v (bandId (b, "Q"));
        d.slope = jlimit (0, 3, (int) v (bandId (b, "Slope")));
        d.route = (Route) jlimit (0, 2, (int) v (bandId (b, "Route")));
        d.dynamic = v (bandId (b, "Dyn")) > 0.5f;
        d.thresholdDb = v (bandId (b, "Thr"));
        d.ratio = v (bandId (b, "Ratio"));
        d.rangeDb = v (bandId (b, "Range"));
        d.attackMs = v (bandId (b, "Att"));
        d.releaseMs = v (bandId (b, "Rel"));
        d.sidechain = v (bandId (b, "Sc")) > 0.5f;
        d.solo = v (bandId (b, "Solo")) > 0.5f;
    }
    p.comp.on = v ("compOn") > 0.5f;
    p.comp.thresholdDb = v ("compThr"); p.comp.ratio = v ("compRatio");
    p.comp.attackMs = v ("compAtt"); p.comp.releaseMs = v ("compRel"); p.comp.makeupDb = v ("compMakeup");
    p.outputDb = v ("output");
    return p;
}

void ParallelDynEqProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, jmax (16, samplesPerBlock), jmax (1, getTotalNumOutputChannels()));
    engine.snapParams (readParams());
    setLatencySamples (0);
    bypassMix.prepare (sampleRate, 0.02, bypassParam->get() ? 1.0 : 0.0);
    for (auto& d : dryScratch) d.assign ((size_t) jmax (16, samplesPerBlock), 0.0f);
}

void ParallelDynEqProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    const xazaui::VisualTap::Block visualBlock (visualTap, buffer);
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples(), chans = jmin (2, getMainBusNumOutputChannels());
    auto scBus = getBusCount (true) > 1 && getBus (true, 1)->isEnabled() ? getBusBuffer (buffer, true, 1) : AudioBuffer<float>();
    const int scChans = jmin (2, scBus.getNumChannels());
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
    const float* scPtrs[2] = { scChans > 0 ? scBus.getReadPointer (0) : nullptr, scChans > 1 ? scBus.getReadPointer (1) : nullptr };
    engine.process (ptrs, scChans > 0 ? scPtrs : nullptr, scChans, n);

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

const std::vector<ParallelDynEqProcessor::FactoryPreset>& ParallelDynEqProcessor::factoryPresets()
{
    // band, on, type (0 Bell, 1 Low Shelf, 2 High Shelf, 3 Low Cut, 4 High Cut), freq, gain, q, slope, route, dynamic, threshold, ratio, range, attack, release
    struct B { int band; float on, type, freq, gain, q, slope, route, dyn, thr, ratio, range, att, rel; };
    auto pr = [] (const char* name, std::vector<B> bands)
    {
        FactoryPreset fp { name, { { "output", 0.0f }, { "compOn", 0.0f }, { "compThr", -18.0f }, { "compRatio", 2.0f }, { "compAtt", 10.0f }, { "compRel", 150.0f }, { "compMakeup", 0.0f } } };
        for (int b = 0; b < numBands; ++b)
        {
            B d { b, 0, (float) defaultTypes[b], defaultFreqs[b], 0, 0.707f, 1, 0, 0, -30, 3, -6, 10, 150 };
            for (const auto& x : bands) if (x.band == b) d = x;
            for (auto [id, v] : std::initializer_list<std::pair<const char*, float>> { { "On", d.on }, { "Type", d.type }, { "Freq", d.freq }, { "Gain", d.gain }, { "Q", d.q },
                     { "Slope", d.slope }, { "Route", d.route }, { "Dyn", d.dyn }, { "Thr", d.thr }, { "Ratio", d.ratio }, { "Range", d.range }, { "Att", d.att }, { "Rel", d.rel } })
                fp.values.push_back ({ bandId (b, id), v });
            fp.values.push_back ({ bandId (b, "Sc"), 0.0f }); fp.values.push_back ({ bandId (b, "Solo"), 0.0f });
        }
        return fp;
    };
    static const std::vector<FactoryPreset> presets {
        pr ("Init", {}),
        pr ("Harsh Tamer 3 kHz", { { 2, 1, 0, 3150, 0, 2.0f, 1, 0, 1, -32, 3, -5, 5, 120 } }),
        pr ("Low End Control", { { 0, 1, 3, 25, 0, 0.707f, 1, 0, 0, -30, 3, -6, 10, 150 }, { 1, 1, 1, 120, 0, 0.7f, 1, 0, 1, -24, 2.5f, -4, 20, 250 } }),
        pr ("Sibilance Dip (Mid)", { { 3, 1, 0, 6800, 0, 3.0f, 1, 1, 1, -36, 4, -6, 1, 80 } }),
        pr ("Upward Air", { { 4, 1, 2, 10000, 0, 0.7f, 1, 0, 1, -45, 2, 3, 30, 300 } }),
        [&pr] { auto f = pr ("Kick Ducks Bass (SC)", { { 1, 1, 1, 90, 0, 0.7f, 1, 0, 1, -30, 4, -6, 2, 80 } });
                for (auto& [id, v] : f.values) if (id == bandId (1, "Sc")) v = 1.0f;
                return f; }(),
        pr ("Side Low Mud", { { 1, 1, 1, 200, 0, 0.7f, 1, 2, 1, -40, 4, -8, 10, 200 } }),
        [&pr] { auto f = pr ("Glue: Dynamic Bite + Comp", { { 1, 1, 1, 90, 1.0f, 0.7f, 1, 0, 0, -30, 3, -6, 10, 150 }, { 3, 1, 0, 2500, 0, 1.5f, 1, 0, 1, -30, 3, -3, 5, 100 },
                                                { 4, 1, 2, 12000, 1.5f, 0.7f, 1, 0, 0, -30, 3, -6, 10, 150 } });
                for (auto& [id, v] : f.values) { if (id == "compOn") v = 1.0f; if (id == "compThr") v = -16.0f; if (id == "compRatio") v = 1.5f; if (id == "compAtt") v = 30.0f; if (id == "compRel") v = 300.0f; if (id == "compMakeup") v = 1.0f; }
                return f; }(),
    };
    return presets;
}

void ParallelDynEqProcessor::applyFactoryPreset (int index)
{
    const auto& list = factoryPresets();
    if (index < 0 || index >= (int) list.size()) return;
    for (const auto& [id, value] : list[(size_t) index].values)
        if (auto* p = state.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void ParallelDynEqProcessor::getStateInformation (MemoryBlock& destData)
{
    auto s = state.copyState();
    s.setProperty ("formatVersion", 1, nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, destData);
}

void ParallelDynEqProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (state.state.getType()))
            state.replaceState (ValueTree::fromXml (*xml));
}

AudioProcessorEditor* ParallelDynEqProcessor::createEditor() { return new ParallelDynEqEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ParallelDynEqProcessor(); }
