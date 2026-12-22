#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;

namespace ids
{
    static const char* input = "input";     static const char* ceiling = "ceiling"; static const char* release = "release";
    static const char* adaptive = "adaptive"; static const char* lookahead = "lookahead"; static const char* link = "link";
    static const char* os = "os";           static const char* match = "match";     static const char* delta = "delta";
    static const char* bypass = "bypass";
}

AudioProcessorValueTreeState::ParameterLayout TruePeakLimiterProcessor::createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout l;
    auto db = [] (const char* id, const char* name, float lo, float hi, float def, const char* unit)
    {
        const String u (unit);
        return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (lo, hi, 0.01f), def,
                                                      AudioParameterFloatAttributes().withLabel (u)
                                                          .withStringFromValueFunction ([u] (float v, int) { return String (v, 2) + " " + u; }));
    };
    auto pct = [] (const char* id, const char* name, float def)
    {
        return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (0.0f, 100.0f, 0.1f), def,
                                                      AudioParameterFloatAttributes().withLabel ("%")
                                                          .withStringFromValueFunction ([] (float v, int) { return String (v, 1) + " %"; }));
    };
    auto ms = [] (const char* id, const char* name, float lo, float hi, float def)
    {
        NormalisableRange<float> r (lo, hi, 0.01f);
        r.setSkewForCentre (std::sqrt (lo * hi));
        return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def,
                                                      AudioParameterFloatAttributes().withLabel ("ms")
                                                          .withStringFromValueFunction ([] (float v, int) { return v < 10.0f ? String (v, 2) + " ms" : String (v, 0) + " ms"; }));
    };
    l.add (db (ids::input, "Input", -12.0f, 24.0f, 0.0f, "dB"));
    l.add (db (ids::ceiling, "Ceiling", -12.0f, 0.0f, -1.0f, "dBTP"));
    l.add (ms (ids::release, "Release", 1.0f, 1000.0f, 80.0f));
    l.add (pct (ids::adaptive, "Adaptive Release", 50.0f));
    l.add (ms (ids::lookahead, "Lookahead", 0.5f, 5.0f, 2.0f));
    l.add (pct (ids::link, "Stereo Link", 100.0f));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { ids::os, 1 }, "Oversampling", StringArray { "1x", "2x", "4x" }, 2));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { ids::match, 1 }, "Gain Match", false));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { ids::delta, 1 }, "Delta", false));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { ids::bypass, 1 }, "Bypass", false));
    return l;
}

TruePeakLimiterProcessor::TruePeakLimiterProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "XazaTruePeakLimiter", createLayout())
{
    bypassParam = dynamic_cast<AudioParameterBool*> (state.getParameter (ids::bypass));
    engine.prepare (48000.0, 512, 2);   // so the latency is known before the host prepares (re-done in prepareToPlay)
    setLatencySamples (engine.latency());
}

bool TruePeakLimiterProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo()) return false;
    return layouts.getMainInputChannelSet() == out;
}

xaza::tpl::Params TruePeakLimiterProcessor::readParams() const
{
    auto v = [this] (const char* id) { return state.getRawParameterValue (id)->load(); };
    xaza::tpl::Params p;
    p.inputDb = v (ids::input);
    p.ceilingDb = v (ids::ceiling);
    p.releaseMs = v (ids::release);
    p.adaptive = v (ids::adaptive) * 0.01;
    p.lookaheadMs = v (ids::lookahead);
    p.link = v (ids::link) * 0.01;
    p.oversamplingIndex = (int) v (ids::os);
    p.gainMatch = v (ids::match) > 0.5f;
    p.delta = v (ids::delta) > 0.5f;
    return p;
}

void TruePeakLimiterProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    const int chans = jmax (1, getTotalNumOutputChannels());
    engine.prepare (sampleRate, jmax (16, samplesPerBlock), chans);
    engine.snapParams (readParams());
    setLatencySamples (engine.latency());
    bypassDelay.prepare (chans, engine.latency());
    bypassDelay.setDelay (engine.latency());
    bypassMix.prepare (sampleRate, 0.02, bypassParam->get() ? 1.0 : 0.0);
    for (auto& d : dryScratch) d.assign ((size_t) jmax (16, samplesPerBlock), 0.0f);
    historyInterval = jmax (64, (int) (sampleRate / 60.0));
}

void TruePeakLimiterProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    const xazaui::VisualTap::Block visualBlock (visualTap, buffer);
    ScopedNoDenormals noDenormals;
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

    // history (~60 points per second): driven input peak, output true peak, gain reduction
    auto& m = meters();
    accIn = jmax (accIn, m.inputPeakDb.load());
    accOut = jmax (accOut, m.outputTruePeakDb.load());
    accGr = jmin (accGr, m.gainReductionDb.load());
    historyCount += n;
    if (historyCount >= historyInterval)
    {
        const int w = historyWrite.load (std::memory_order_relaxed);
        history[(size_t) w].inDb.store (accIn, std::memory_order_relaxed);
        history[(size_t) w].outDb.store (accOut, std::memory_order_relaxed);
        history[(size_t) w].grDb.store (accGr, std::memory_order_relaxed);
        historyWrite.store ((w + 1) % historySize, std::memory_order_release);
        accIn = accOut = -120.0f; accGr = 0.0f;
        historyCount = 0;
    }
}

const std::vector<TruePeakLimiterProcessor::FactoryPreset>& TruePeakLimiterProcessor::factoryPresets()
{
    static const std::vector<FactoryPreset> presets {
        { "Init",                    { { "input", 0.0f }, { "ceiling", -1.0f }, { "release", 80.0f }, { "adaptive", 50.0f }, { "lookahead", 2.0f }, { "link", 100.0f }, { "os", 2.0f } } },
        { "Transparent -1 dBTP",     { { "input", 2.0f }, { "ceiling", -1.0f }, { "release", 150.0f }, { "adaptive", 70.0f }, { "lookahead", 3.0f }, { "link", 100.0f }, { "os", 2.0f } } },
        { "Streaming Master",        { { "input", 4.0f }, { "ceiling", -1.0f }, { "release", 100.0f }, { "adaptive", 60.0f }, { "lookahead", 2.0f }, { "link", 100.0f }, { "os", 2.0f } } },
        { "Loud Modern",             { { "input", 8.0f }, { "ceiling", -0.8f }, { "release", 40.0f }, { "adaptive", 80.0f }, { "lookahead", 1.5f }, { "link", 80.0f }, { "os", 2.0f } } },
        { "Punchy Transients",       { { "input", 5.0f }, { "ceiling", -1.0f }, { "release", 25.0f }, { "adaptive", 40.0f }, { "lookahead", 0.7f }, { "link", 100.0f }, { "os", 2.0f } } },
        { "Bass-Heavy (low distortion)", { { "input", 5.0f }, { "ceiling", -1.0f }, { "release", 200.0f }, { "adaptive", 100.0f }, { "lookahead", 5.0f }, { "link", 100.0f }, { "os", 2.0f } } },
        { "Wide Stereo (unlinked)",  { { "input", 4.0f }, { "ceiling", -1.0f }, { "release", 80.0f }, { "adaptive", 50.0f }, { "lookahead", 2.0f }, { "link", 40.0f }, { "os", 2.0f } } },
        { "Safety Ceiling -0.1",     { { "input", 0.0f }, { "ceiling", -0.1f }, { "release", 300.0f }, { "adaptive", 50.0f }, { "lookahead", 2.0f }, { "link", 100.0f }, { "os", 0.0f } } },
        { "Broadcast -2 dBTP",       { { "input", 2.0f }, { "ceiling", -2.0f }, { "release", 120.0f }, { "adaptive", 60.0f }, { "lookahead", 3.0f }, { "link", 100.0f }, { "os", 2.0f } } },
    };
    return presets;
}

void TruePeakLimiterProcessor::applyFactoryPreset (int index)
{
    const auto& list = factoryPresets();
    if (index < 0 || index >= (int) list.size()) return;
    for (const auto& [id, value] : list[(size_t) index].values)
        if (auto* p = state.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void TruePeakLimiterProcessor::getStateInformation (MemoryBlock& destData)
{
    auto s = state.copyState();
    s.setProperty ("formatVersion", 1, nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, destData);
}

void TruePeakLimiterProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (state.state.getType()))
            state.replaceState (ValueTree::fromXml (*xml));
}

AudioProcessorEditor* TruePeakLimiterProcessor::createEditor() { return new TruePeakLimiterEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new TruePeakLimiterProcessor(); }
