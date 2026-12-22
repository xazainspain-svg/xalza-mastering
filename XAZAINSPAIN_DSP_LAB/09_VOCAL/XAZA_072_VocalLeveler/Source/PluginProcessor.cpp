#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;

namespace ids
{
    static const char* gate = "gate";       static const char* comp = "comp";     static const char* release = "release";
    static const char* makeup = "makeup";   static const char* ceiling = "ceiling"; static const char* output = "output";
    static const char* schpf = "schpf";     static const char* bypass = "bypass";
}

namespace steps
{
    static const float hpfHz[] = { 0.0f, 80.0f, 120.0f, 180.0f };
}

AudioProcessorValueTreeState::ParameterLayout VocalLevelerProcessor::createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout l;
    auto num = [] (const char* id, const char* name, float lo, float hi, float def, const char* unit, int decimals, float centre = 0.0f)
    {
        NormalisableRange<float> r (lo, hi, 0.01f);
        if (centre > 0.0f) r.setSkewForCentre (centre);
        const String u (unit);
        return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def,
                                                      AudioParameterFloatAttributes().withLabel (u)
                                                          .withStringFromValueFunction ([u, decimals] (float v, int) { return String (v, decimals) + (u.isEmpty() ? "" : " " + u); }));
    };
    auto choice = [] (const char* id, const char* name, StringArray items, int def) { return std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, items, def); };
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { ids::gate, 1 }, "Gate", NormalisableRange<float> (-80.0f, -20.0f, 0.1f), -80.0f,
                                                  AudioParameterFloatAttributes().withLabel ("dB")
                                                      .withStringFromValueFunction ([] (float v, int) { return v <= -79.9f ? String ("Off") : String (v, 1) + " dB"; })));
    l.add (num (ids::comp, "Compression", 0.0f, 100.0f, 40.0f, "%", 0));
    l.add (choice (ids::release, "Release", { "Fast", "Medium", "Slow" }, 1));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { ids::makeup, 1 }, "Auto Makeup", true));
    l.add (num (ids::ceiling, "Ceiling", -12.0f, 0.0f, -1.0f, "dB", 1));
    l.add (num (ids::output, "Output", -12.0f, 12.0f, 0.0f, "dB", 1));
    l.add (choice (ids::schpf, "Sidechain HPF", { "Off", "80 Hz", "120 Hz", "180 Hz" }, 1));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { ids::bypass, 1 }, "Bypass", false));
    return l;
}

VocalLevelerProcessor::VocalLevelerProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "XazaVocalLeveler", createLayout())
{
    bypassParam = dynamic_cast<AudioParameterBool*> (state.getParameter (ids::bypass));
}

bool VocalLevelerProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo()) return false;
    return layouts.getMainInputChannelSet() == out;
}

xaza::vlv::Params VocalLevelerProcessor::readParams() const
{
    auto v = [this] (const char* id) { return state.getRawParameterValue (id)->load(); };
    xaza::vlv::Params p;
    p.gateDb = v (ids::gate);
    p.compression = v (ids::comp);
    p.release = (xaza::vlv::Release) jlimit (0, 2, (int) v (ids::release));
    p.autoMakeup = v (ids::makeup) > 0.5f;
    p.ceilingDb = v (ids::ceiling);
    p.outputDb = v (ids::output);
    p.sidechainHpfHz = steps::hpfHz[jlimit (0, 3, (int) v (ids::schpf))];
    return p;
}

double VocalLevelerProcessor::staticCurveDb (double levelDb) const
{
    const auto p = readParams();
    return xaza::vlv::steadyOutputDb (levelDb, p);
}

void VocalLevelerProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    const int chans = jmax (1, getTotalNumOutputChannels());
    engine.prepare (sampleRate, jmax (16, samplesPerBlock), chans);
    engine.snapParams (readParams());
    setLatencySamples (engine.latency());
    bypassMix.prepare (sampleRate, 0.02, bypassParam->get() ? 1.0 : 0.0);
    for (auto& d : dryScratch) d.assign ((size_t) jmax (16, samplesPerBlock), 0.0f);
    for (auto& d : dryDelay) d.assign ((size_t) jmax (1, engine.latency()), 0.0f);
    dryPos = 0;
    historyInterval = jmax (64, (int) (sampleRate / 60.0));
}

void VocalLevelerProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    const xazaui::VisualTap::Block visualBlock (visualTap, buffer);
    ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples(), chans = jmin (2, buffer.getNumChannels());
    for (int c = getTotalNumInputChannels(); c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, n);
    if (n == 0) return;

    bypassMix.setTarget (bypassParam->get() ? 1.0 : 0.0);
    const bool bypassActive = bypassMix.isSmoothing() || bypassMix.getCurrent() > 0.0;
    {   // the dry signal for the bypass crossfade is delayed by the look-ahead, always (so a crossfade is aligned)
        const int L = (int) dryDelay[0].size();
        if ((int) dryScratch[0].size() < n) for (auto& d : dryScratch) d.resize ((size_t) n);
        int pos = dryPos;
        for (int i = 0; i < n; ++i)
        {
            for (int c = 0; c < chans; ++c)
            {
                auto& d = dryDelay[(size_t) c];
                dryScratch[(size_t) c][(size_t) i] = d[(size_t) pos];
                d[(size_t) pos] = buffer.getReadPointer (c)[i];
            }
            pos = (pos + 1) % L;
        }
        dryPos = pos;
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

    auto& m = meters();
    accIn = jmax (accIn, m.inputPeakDb.load());
    accOut = jmax (accOut, m.outputPeakDb.load());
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

const std::vector<VocalLevelerProcessor::FactoryPreset>& VocalLevelerProcessor::factoryPresets()
{
    // gate dB (-80 off), compression %, release (0 fast / 1 medium / 2 slow), ceiling dB, output dB, SC HPF (0 off / 1 80 / 2 120 / 3 180)
    auto pr = [] (const char* name, float gt, float cp, float rl, float ce, float out, float hp)
    { return FactoryPreset { name, { { "gate", gt }, { "comp", cp }, { "release", rl }, { "makeup", 1.0f }, { "ceiling", ce }, { "output", out }, { "schpf", hp } } }; };
    static const std::vector<FactoryPreset> presets {
        pr ("Init",                  -80, 40, 1, -1, 0, 1),
        pr ("Lead Vocal Even",       -55, 55, 1, -1, 0, 1),
        pr ("Rap Upfront",           -50, 75, 0, -1, 1, 2),
        pr ("Podcast Voice",         -48, 65, 1, -2, 0, 2),
        pr ("Backing Vocals Tucked", -60, 70, 2, -3, -2, 2),
        pr ("Gentle Ballad",         -80, 30, 2, -1, 0, 1),
        pr ("Noisy Room Gate",       -42, 50, 1, -1, 0, 3),
        pr ("Hard Level",            -55, 100, 0, -1, 0, 2),
    };
    return presets;
}

void VocalLevelerProcessor::applyFactoryPreset (int index)
{
    const auto& list = factoryPresets();
    if (index < 0 || index >= (int) list.size()) return;
    for (const auto& [id, value] : list[(size_t) index].values)
        if (auto* p = state.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void VocalLevelerProcessor::getStateInformation (MemoryBlock& destData)
{
    auto s = state.copyState();
    s.setProperty ("formatVersion", 1, nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, destData);
}

void VocalLevelerProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (state.state.getType()))
            state.replaceState (ValueTree::fromXml (*xml));
}

AudioProcessorEditor* VocalLevelerProcessor::createEditor() { return new VocalLevelerEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new VocalLevelerProcessor(); }
