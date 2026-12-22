#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;
using namespace xaza::mbcomp;

AudioProcessorValueTreeState::ParameterLayout MultibandCompProcessor::createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout l;
    auto num = [] (const String& id, const String& name, float lo, float hi, float def, const char* unit, int decimals, float centre = 0.0f)
    {
        NormalisableRange<float> r (lo, hi, 0.01f);
        if (centre > 0.0f) r.setSkewForCentre (centre);
        const String u (unit);
        return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def,
                                                      AudioParameterFloatAttributes().withLabel (u)
                                                          .withStringFromValueFunction ([u, decimals] (float v, int) { return String (v, decimals) + (u.isEmpty() ? "" : " " + u); }));
    };
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "bands", 1 }, "Bands", StringArray { "2", "3", "4" }, 1));
    const float xoDef[3] = { 150.0f, 2000.0f, 8000.0f };
    for (int i = 0; i < 3; ++i)
        l.add (num ("xo" + String (i + 1), "Crossover " + String (i + 1), 20.0f, 20000.0f, xoDef[i], "Hz", 0, 1000.0f));
    l.add (num ("knee", "Knee", 0.0f, 24.0f, 6.0f, "dB", 1));
    l.add (num ("detector", "Detector RMS", 0.0f, 100.0f, 0.0f, "%", 0));
    l.add (num ("link", "Stereo Link", 0.0f, 100.0f, 100.0f, "%", 0));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "stereo", 1 }, "Stereo Mode", StringArray { "Stereo", "Mid/Side" }, 0));
    l.add (num ("mix", "Mix", 0.0f, 100.0f, 100.0f, "%", 0));
    l.add (num ("output", "Output", -24.0f, 12.0f, 0.0f, "dB", 1));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "delta", 1 }, "Delta", false));
    for (int b = 0; b < maxBands; ++b)
    {
        const String n = "Band " + String (b + 1) + " ";
        l.add (std::make_unique<AudioParameterBool> (ParameterID { bandId (b, "on"), 1 }, n + "On", true));
        l.add (std::make_unique<AudioParameterBool> (ParameterID { bandId (b, "solo"), 1 }, n + "Solo", false));
        l.add (num (bandId (b, "thr"), n + "Threshold", -60.0f, 0.0f, -20.0f, "dB", 1));
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { bandId (b, "ratio"), 1 }, n + "Ratio",
                                                      [] { NormalisableRange<float> r (1.0f, 20.0f, 0.01f); r.setSkewForCentre (3.0f); return r; }(), 2.0f,
                                                      AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v, 2) + ":1"; })));
        l.add (num (bandId (b, "att"), n + "Attack", 0.1f, 200.0f, 10.0f, "ms", 1, 10.0f));
        l.add (num (bandId (b, "rel"), n + "Release", 5.0f, 2000.0f, 150.0f, "ms", 0, 150.0f));
        l.add (num (bandId (b, "makeup"), n + "Makeup", -12.0f, 24.0f, 0.0f, "dB", 1));
    }
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "bypass", 1 }, "Bypass", false));
    return l;
}

MultibandCompProcessor::MultibandCompProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "XazaMultibandComp", createLayout())
{
    bypassParam = dynamic_cast<AudioParameterBool*> (state.getParameter ("bypass"));
}

bool MultibandCompProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo()) return false;
    return layouts.getMainInputChannelSet() == out;
}

Params MultibandCompProcessor::readParams() const
{
    auto v = [this] (const String& id) { return state.getRawParameterValue (id)->load(); };
    Params p;
    p.numBands = 2 + (int) v ("bands");
    for (int i = 0; i < 3; ++i) p.crossoverHz[(size_t) i] = v ("xo" + String (i + 1));
    p.kneeDb = v ("knee");
    p.detectorRms = v ("detector") * 0.01;
    p.link = v ("link") * 0.01;
    p.stereo = v ("stereo") > 0.5f ? StereoMode::MidSide : StereoMode::Stereo;
    p.mix = v ("mix") * 0.01;
    p.outputDb = v ("output");
    p.delta = v ("delta") > 0.5f;
    for (int b = 0; b < maxBands; ++b)
    {
        auto& bp = p.bands[(size_t) b];
        bp.on = v (bandId (b, "on")) > 0.5f;
        bp.solo = v (bandId (b, "solo")) > 0.5f;
        bp.thresholdDb = v (bandId (b, "thr"));
        bp.ratio = v (bandId (b, "ratio"));
        bp.attackMs = v (bandId (b, "att"));
        bp.releaseMs = v (bandId (b, "rel"));
        bp.makeupDb = v (bandId (b, "makeup"));
    }
    return p;
}

void MultibandCompProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    const int chans = jmax (1, getTotalNumOutputChannels());
    engine.prepare (sampleRate, jmax (16, samplesPerBlock), chans);
    engine.snapParams (readParams());
    setLatencySamples (0);
    bypassMix.prepare (sampleRate, 0.02, bypassParam->get() ? 1.0 : 0.0);
    for (auto& d : dryScratch) d.assign ((size_t) jmax (16, samplesPerBlock), 0.0f);
}

void MultibandCompProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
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

const std::vector<MultibandCompProcessor::FactoryPreset>& MultibandCompProcessor::factoryPresets()
{
    // band values: threshold, ratio, attack, release, makeup
    auto preset = [] (const char* name, int bands, std::array<float, 3> xo, float knee, float det,
                      std::array<std::array<float, 5>, 4> b, float mix = 100.0f, int stereoMode = 0)
    {
        FactoryPreset p { name, {} };
        p.values.push_back ({ "bands", (float) (bands - 2) });
        for (int i = 0; i < 3; ++i) p.values.push_back ({ "xo" + String (i + 1), xo[(size_t) i] });
        p.values.push_back ({ "knee", knee });
        p.values.push_back ({ "detector", det });
        p.values.push_back ({ "link", 100.0f });
        p.values.push_back ({ "stereo", (float) stereoMode });
        p.values.push_back ({ "mix", mix });
        p.values.push_back ({ "delta", 0.0f });
        for (int k = 0; k < 4; ++k)
        {
            const auto& v = b[(size_t) k];
            p.values.push_back ({ bandId (k, "on"), 1.0f });
            p.values.push_back ({ bandId (k, "solo"), 0.0f });
            p.values.push_back ({ bandId (k, "thr"), v[0] });
            p.values.push_back ({ bandId (k, "ratio"), v[1] });
            p.values.push_back ({ bandId (k, "att"), v[2] });
            p.values.push_back ({ bandId (k, "rel"), v[3] });
            p.values.push_back ({ bandId (k, "makeup"), v[4] });
        }
        return p;
    };
    static const std::vector<FactoryPreset> presets {
        preset ("Init",                 3, { 150, 2000, 8000 }, 6, 0,   {{ { -20, 2, 10, 150, 0 }, { -20, 2, 10, 150, 0 }, { -20, 2, 10, 150, 0 }, { -20, 2, 10, 150, 0 } }}),
        preset ("Master Gentle",        3, { 120, 2500, 8000 }, 12, 60, {{ { -22, 1.5f, 30, 250, 0.5f }, { -24, 1.4f, 20, 200, 0.5f }, { -26, 1.5f, 10, 150, 0.5f }, { -20, 2, 10, 150, 0 } }}),
        preset ("Low-End Control",      3, { 120, 2000, 8000 }, 6, 50,  {{ { -24, 3, 30, 200, 1 }, { 0, 1, 10, 150, 0 }, { 0, 1, 10, 150, 0 }, { 0, 1, 10, 150, 0 } }}),
        preset ("De-Harsh 2-5 kHz",     4, { 200, 2000, 5000 }, 6, 0,   {{ { 0, 1, 10, 150, 0 }, { 0, 1, 10, 150, 0 }, { -30, 4, 2, 80, 0 }, { 0, 1, 10, 150, 0 } }}),
        preset ("Smooth Top (De-Ess)",  3, { 200, 5500, 9000 }, 3, 0,   {{ { 0, 1, 10, 150, 0 }, { 0, 1, 10, 150, 0 }, { -32, 6, 0.5f, 60, 0 }, { 0, 1, 10, 150, 0 } }}),
        preset ("Drum Bus Glue",        3, { 100, 1500, 8000 }, 6, 20,  {{ { -20, 3, 20, 120, 2 }, { -22, 2.5f, 15, 100, 2 }, { -24, 2, 5, 80, 1 }, { -20, 2, 10, 150, 0 } }}),
        preset ("Vocal Level",          3, { 200, 3000, 9000 }, 8, 60,  {{ { -30, 2, 10, 150, 0 }, { -26, 3, 8, 150, 3 }, { -30, 3, 3, 100, 1 }, { -20, 2, 10, 150, 0 } }}),
        preset ("Parallel Upward Lift", 4, { 120, 1000, 6000 }, 3, 30,  {{ { -45, 6, 1, 120, 12 }, { -45, 6, 1, 120, 12 }, { -45, 6, 1, 120, 12 }, { -45, 6, 1, 120, 12 } }}, 30.0f),
        preset ("Wide Side Control",    3, { 200, 3000, 9000 }, 6, 40,  {{ { -30, 3, 20, 200, 0 }, { -26, 2, 15, 150, 0 }, { -28, 2, 10, 120, 0 }, { -20, 2, 10, 150, 0 } }}, 100.0f, 1),
    };
    return presets;
}

void MultibandCompProcessor::applyFactoryPreset (int index)
{
    const auto& list = factoryPresets();
    if (index < 0 || index >= (int) list.size()) return;
    for (const auto& [id, value] : list[(size_t) index].values)
        if (auto* p = state.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void MultibandCompProcessor::getStateInformation (MemoryBlock& destData)
{
    auto s = state.copyState();
    s.setProperty ("formatVersion", 1, nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, destData);
}

void MultibandCompProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (state.state.getType()))
            state.replaceState (ValueTree::fromXml (*xml));
}

AudioProcessorEditor* MultibandCompProcessor::createEditor() { return new MultibandCompEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new MultibandCompProcessor(); }
