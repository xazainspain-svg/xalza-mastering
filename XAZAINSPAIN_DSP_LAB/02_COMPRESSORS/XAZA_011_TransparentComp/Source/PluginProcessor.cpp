#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;

namespace ids
{
    static const char* threshold = "threshold"; static const char* ratio = "ratio";     static const char* knee = "knee";
    static const char* attack = "attack";       static const char* release = "release"; static const char* autorel = "autorel";
    static const char* detector = "detector";   static const char* schpf = "schpf";     static const char* link = "link";
    static const char* stereo = "stereo";       static const char* makeup = "makeup";   static const char* automakeup = "automakeup";
    static const char* mix = "mix";             static const char* delta = "delta";     static const char* output = "output";
    static const char* bypass = "bypass";
}

AudioProcessorValueTreeState::ParameterLayout TransparentCompProcessor::createLayout()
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
    l.add (num (ids::threshold, "Threshold", -60.0f, 0.0f, -18.0f, "dB", 1));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { ids::ratio, 1 }, "Ratio",
                                                  [] { NormalisableRange<float> r (1.0f, 20.0f, 0.01f); r.setSkewForCentre (3.0f); return r; }(), 2.0f,
                                                  AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v, 2) + ":1"; })));
    l.add (num (ids::knee, "Knee", 0.0f, 24.0f, 6.0f, "dB", 1));
    l.add (num (ids::attack, "Attack", 0.05f, 200.0f, 10.0f, "ms", 2, 5.0f));
    l.add (num (ids::release, "Release", 5.0f, 3000.0f, 150.0f, "ms", 0, 150.0f));
    l.add (num (ids::autorel, "Auto Release", 0.0f, 100.0f, 0.0f, "%", 0));
    l.add (num (ids::detector, "Detector RMS", 0.0f, 100.0f, 0.0f, "%", 0));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { ids::schpf, 1 }, "Sidechain HPF", NormalisableRange<float> (0.0f, 400.0f, 1.0f), 0.0f,
                                                  AudioParameterFloatAttributes().withLabel ("Hz")
                                                      .withStringFromValueFunction ([] (float v, int) { return v < 20.0f ? String ("Off") : String ((int) v) + " Hz"; })));
    l.add (num (ids::link, "Stereo Link", 0.0f, 100.0f, 100.0f, "%", 0));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { ids::stereo, 1 }, "Stereo Mode", StringArray { "Stereo", "Mid/Side" }, 0));
    l.add (num (ids::makeup, "Makeup", -12.0f, 24.0f, 0.0f, "dB", 1));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { ids::automakeup, 1 }, "Auto Makeup", false));
    l.add (num (ids::mix, "Mix", 0.0f, 100.0f, 100.0f, "%", 0));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { ids::delta, 1 }, "Delta", false));
    l.add (num (ids::output, "Output", -24.0f, 12.0f, 0.0f, "dB", 1));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { ids::bypass, 1 }, "Bypass", false));
    return l;
}

TransparentCompProcessor::TransparentCompProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "XazaTransparentComp", createLayout())
{
    bypassParam = dynamic_cast<AudioParameterBool*> (state.getParameter (ids::bypass));
}

bool TransparentCompProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo()) return false;
    return layouts.getMainInputChannelSet() == out;
}

xaza::tcomp::Params TransparentCompProcessor::readParams() const
{
    auto v = [this] (const char* id) { return state.getRawParameterValue (id)->load(); };
    xaza::tcomp::Params p;
    p.thresholdDb = v (ids::threshold);
    p.ratio = v (ids::ratio);
    p.kneeDb = v (ids::knee);
    p.attackMs = v (ids::attack);
    p.releaseMs = v (ids::release);
    p.autoRelease = v (ids::autorel) * 0.01;
    p.detectorRms = v (ids::detector) * 0.01;
    p.sidechainHpfHz = v (ids::schpf);
    p.link = v (ids::link) * 0.01;
    p.stereo = v (ids::stereo) > 0.5f ? xaza::tcomp::StereoMode::MidSide : xaza::tcomp::StereoMode::Stereo;
    p.makeupDb = v (ids::makeup);
    p.autoMakeup = v (ids::automakeup) > 0.5f;
    p.mix = v (ids::mix) * 0.01;
    p.delta = v (ids::delta) > 0.5f;
    p.outputDb = v (ids::output);
    return p;
}

double TransparentCompProcessor::staticCurveDb (double levelDb) const
{
    const auto p = readParams();
    return levelDb + xaza::tcomp::staticGainDb (levelDb, p);
}

void TransparentCompProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    const int chans = jmax (1, getTotalNumOutputChannels());
    engine.prepare (sampleRate, jmax (16, samplesPerBlock), chans);
    engine.snapParams (readParams());
    setLatencySamples (0);
    bypassMix.prepare (sampleRate, 0.02, bypassParam->get() ? 1.0 : 0.0);
    for (auto& d : dryScratch) d.assign ((size_t) jmax (16, samplesPerBlock), 0.0f);
    historyInterval = jmax (64, (int) (sampleRate / 60.0));
}

void TransparentCompProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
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

const std::vector<TransparentCompProcessor::FactoryPreset>& TransparentCompProcessor::factoryPresets()
{
    static const std::vector<FactoryPreset> presets {
        { "Init",                 { { "threshold", -18.0f }, { "ratio", 2.0f }, { "knee", 6.0f }, { "attack", 10.0f }, { "release", 150.0f }, { "autorel", 0.0f }, { "detector", 0.0f }, { "schpf", 0.0f }, { "link", 100.0f }, { "makeup", 0.0f }, { "mix", 100.0f } } },
        { "Master Glue 1.5:1",    { { "threshold", -20.0f }, { "ratio", 1.5f }, { "knee", 12.0f }, { "attack", 30.0f }, { "release", 300.0f }, { "autorel", 60.0f }, { "detector", 70.0f }, { "schpf", 90.0f }, { "link", 100.0f }, { "makeup", 1.0f }, { "mix", 100.0f } } },
        { "Gentle Leveling",      { { "threshold", -24.0f }, { "ratio", 2.0f }, { "knee", 18.0f }, { "attack", 50.0f }, { "release", 800.0f }, { "autorel", 80.0f }, { "detector", 100.0f }, { "schpf", 60.0f }, { "link", 100.0f }, { "makeup", 2.0f }, { "mix", 100.0f } } },
        { "Transient Friendly",   { { "threshold", -18.0f }, { "ratio", 2.0f }, { "knee", 6.0f }, { "attack", 40.0f }, { "release", 120.0f }, { "autorel", 40.0f }, { "detector", 30.0f }, { "schpf", 80.0f }, { "link", 100.0f }, { "makeup", 1.5f }, { "mix", 100.0f } } },
        { "Bass-Safe (SC HPF)",   { { "threshold", -20.0f }, { "ratio", 2.0f }, { "knee", 9.0f }, { "attack", 20.0f }, { "release", 250.0f }, { "autorel", 50.0f }, { "detector", 50.0f }, { "schpf", 150.0f }, { "link", 100.0f }, { "makeup", 1.0f }, { "mix", 100.0f } } },
        { "Parallel Density",     { { "threshold", -35.0f }, { "ratio", 6.0f }, { "knee", 3.0f }, { "attack", 1.0f }, { "release", 100.0f }, { "autorel", 30.0f }, { "detector", 0.0f }, { "schpf", 60.0f }, { "link", 100.0f }, { "makeup", 10.0f }, { "mix", 30.0f } } },
        { "Vocal Smooth",         { { "threshold", -24.0f }, { "ratio", 3.0f }, { "knee", 8.0f }, { "attack", 5.0f }, { "release", 120.0f }, { "autorel", 50.0f }, { "detector", 40.0f }, { "schpf", 100.0f }, { "link", 100.0f }, { "makeup", 4.0f }, { "mix", 100.0f } } },
        { "Drum Bus Punch",       { { "threshold", -20.0f }, { "ratio", 4.0f }, { "knee", 4.0f }, { "attack", 25.0f }, { "release", 80.0f }, { "autorel", 0.0f }, { "detector", 0.0f }, { "schpf", 70.0f }, { "link", 100.0f }, { "makeup", 3.0f }, { "mix", 70.0f } } },
        { "Mid/Side Width Control", { { "threshold", -26.0f }, { "ratio", 2.5f }, { "knee", 10.0f }, { "attack", 15.0f }, { "release", 200.0f }, { "autorel", 50.0f }, { "detector", 60.0f }, { "schpf", 120.0f }, { "link", 0.0f }, { "makeup", 1.0f }, { "mix", 100.0f } } },
    };
    return presets;
}

void TransparentCompProcessor::applyFactoryPreset (int index)
{
    const auto& list = factoryPresets();
    if (index < 0 || index >= (int) list.size()) return;
    for (const auto& [id, value] : list[(size_t) index].values)
        if (auto* p = state.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
    if (auto* s = state.getParameter (ids::stereo))
        s->setValueNotifyingHost (String (list[(size_t) index].name).contains ("Mid/Side") ? 1.0f : 0.0f);
}

void TransparentCompProcessor::getStateInformation (MemoryBlock& destData)
{
    auto s = state.copyState();
    s.setProperty ("formatVersion", 1, nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, destData);
}

void TransparentCompProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (state.state.getType()))
            state.replaceState (ValueTree::fromXml (*xml));
}

AudioProcessorEditor* TransparentCompProcessor::createEditor() { return new TransparentCompEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new TransparentCompProcessor(); }
