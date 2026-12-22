#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;

namespace ids
{
    static const char* threshold = "threshold"; static const char* ratio = "ratio";     static const char* attack = "attack";
    static const char* release = "release";     static const char* topology = "topology"; static const char* schpf = "schpf";
    static const char* makeup = "makeup";       static const char* mix = "mix";         static const char* bypass = "bypass";
}

namespace steps
{
    static const float ratios[] = { 1.5f, 2.0f, 4.0f, 10.0f };
    static const float attacksMs[] = { 0.1f, 0.3f, 1.0f, 3.0f, 10.0f, 30.0f };
    static const float releasesMs[] = { 100.0f, 300.0f, 600.0f, 1200.0f, 0.0f };   // 0 = Auto
    static const float hpfHz[] = { 0.0f, 60.0f, 90.0f, 150.0f };
}

AudioProcessorValueTreeState::ParameterLayout BusCompProcessor::createLayout()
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
    l.add (num (ids::threshold, "Threshold", -40.0f, 0.0f, -10.0f, "dB", 1));
    l.add (choice (ids::ratio, "Ratio", { "1.5:1", "2:1", "4:1", "10:1" }, 2));
    l.add (choice (ids::attack, "Attack", { "0.1 ms", "0.3 ms", "1 ms", "3 ms", "10 ms", "30 ms" }, 4));
    l.add (choice (ids::release, "Release", { "0.1 s", "0.3 s", "0.6 s", "1.2 s", "Auto" }, 4));
    l.add (choice (ids::topology, "Topology", { "Feed-Forward", "Feedback" }, 0));
    l.add (choice (ids::schpf, "Sidechain HPF", { "Off", "60 Hz", "90 Hz", "150 Hz" }, 0));
    l.add (num (ids::makeup, "Makeup", 0.0f, 20.0f, 0.0f, "dB", 1));
    l.add (num (ids::mix, "Mix", 0.0f, 100.0f, 100.0f, "%", 0));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { ids::bypass, 1 }, "Bypass", false));
    return l;
}

BusCompProcessor::BusCompProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "XazaBusComp", createLayout())
{
    bypassParam = dynamic_cast<AudioParameterBool*> (state.getParameter (ids::bypass));
}

bool BusCompProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo()) return false;
    return layouts.getMainInputChannelSet() == out;
}

xaza::bus::Params BusCompProcessor::readParams() const
{
    auto v = [this] (const char* id) { return state.getRawParameterValue (id)->load(); };
    auto idx = [&v] (const char* id, int count) { return jlimit (0, count - 1, (int) v (id)); };
    xaza::bus::Params p;
    p.thresholdDb = v (ids::threshold);
    p.ratio = steps::ratios[idx (ids::ratio, 4)];
    p.attackMs = steps::attacksMs[idx (ids::attack, 6)];
    p.releaseMs = steps::releasesMs[idx (ids::release, 5)];
    p.topology = v (ids::topology) > 0.5f ? xaza::bus::Topology::Feedback : xaza::bus::Topology::FeedForward;
    p.sidechainHpfHz = steps::hpfHz[idx (ids::schpf, 4)];
    p.makeupDb = v (ids::makeup);
    p.mix = v (ids::mix) * 0.01;
    return p;
}

double BusCompProcessor::staticCurveDb (double levelDb) const
{
    const auto p = readParams();
    return xaza::bus::steadyOutputDb (levelDb, p);
}

void BusCompProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    const int chans = jmax (1, getTotalNumOutputChannels());
    engine.prepare (sampleRate, jmax (16, samplesPerBlock), chans);
    engine.snapParams (readParams());
    setLatencySamples (0);
    bypassMix.prepare (sampleRate, 0.02, bypassParam->get() ? 1.0 : 0.0);
    for (auto& d : dryScratch) d.assign ((size_t) jmax (16, samplesPerBlock), 0.0f);
    historyInterval = jmax (64, (int) (sampleRate / 60.0));
}

void BusCompProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    const xazaui::VisualTap::Block visualBlock (visualTap, buffer);
    ScopedNoDenormals noDenormals;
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

const std::vector<BusCompProcessor::FactoryPreset>& BusCompProcessor::factoryPresets()
{
    // threshold dB, ratio (0 1.5 / 1 2 / 2 4 / 3 10), attack (0 0.1 .. 5 30 ms), release (0 0.1 / 1 0.3 / 2 0.6 / 3 1.2 s / 4 Auto),
    // topology (0 FF / 1 FB), SC HPF (0 off / 1 60 / 2 90 / 3 150), makeup dB, mix %
    auto pr = [] (const char* name, float th, float ra, float at, float re, float to, float hp, float mu, float mx)
    { return FactoryPreset { name, { { "threshold", th }, { "ratio", ra }, { "attack", at }, { "release", re }, { "topology", to }, { "schpf", hp }, { "makeup", mu }, { "mix", mx } } }; };
    static const std::vector<FactoryPreset> presets {
        pr ("Init",                       -10, 2, 4, 4, 0, 0, 0, 100),
        pr ("Mix Bus Glue 2:1",           -16, 1, 5, 4, 0, 2, 1.5f, 100),
        pr ("Master Touch 1.5:1",         -14, 0, 5, 4, 1, 2, 0.5f, 100),
        pr ("Drum Bus Punch",             -20, 2, 4, 1, 0, 1, 3, 100),
        pr ("Drum Bus Parallel Smash",    -30, 3, 1, 0, 0, 1, 10, 35),
        pr ("Feedback Smooth",            -18, 2, 3, 2, 1, 2, 2, 100),
        pr ("Bass-Safe Glue (SC 150)",    -16, 1, 4, 4, 0, 3, 1, 100),
        pr ("Fast Leveling",              -22, 2, 2, 0, 0, 2, 3, 100),
    };
    return presets;
}

void BusCompProcessor::applyFactoryPreset (int index)
{
    const auto& list = factoryPresets();
    if (index < 0 || index >= (int) list.size()) return;
    for (const auto& [id, value] : list[(size_t) index].values)
        if (auto* p = state.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void BusCompProcessor::getStateInformation (MemoryBlock& destData)
{
    auto s = state.copyState();
    s.setProperty ("formatVersion", 1, nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, destData);
}

void BusCompProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (state.state.getType()))
            state.replaceState (ValueTree::fromXml (*xml));
}

AudioProcessorEditor* BusCompProcessor::createEditor() { return new BusCompEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new BusCompProcessor(); }
