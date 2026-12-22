#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;

namespace ids
{
    static const char* threshold = "threshold"; static const char* ratio = "ratio";     static const char* knee = "knee";
    static const char* attack = "attack";       static const char* peakRel = "peakRelease"; static const char* rmsRel = "rmsRelease";
    static const char* crest = "crest";         static const char* link = "link";       static const char* output = "output";
    static const char* mix = "mix";             static const char* bypass = "bypass";
}

AudioProcessorValueTreeState::ParameterLayout MasterCompProcessor::createLayout()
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
    l.add (num (ids::threshold, "Threshold", -40.0f, 0.0f, -18.0f, "dB", 1));
    l.add (num (ids::ratio, "Ratio", 1.0f, 20.0f, 2.0f, ":1", 2, 3.0f));
    l.add (num (ids::knee, "Knee", 0.0f, 24.0f, 6.0f, "dB", 1));
    l.add (num (ids::attack, "Attack", 0.1f, 100.0f, 10.0f, "ms", 1, 10.0f));
    l.add (num (ids::peakRel, "Peak Release", 5.0f, 1000.0f, 80.0f, "ms", 0, 80.0f));
    l.add (num (ids::rmsRel, "RMS Release", 20.0f, 3000.0f, 400.0f, "ms", 0, 400.0f));
    l.add (num (ids::crest, "Crest", 0.0f, 30.0f, 12.0f, "dB", 1));
    l.add (num (ids::link, "Stereo Link", 0.0f, 100.0f, 100.0f, "%", 0));
    l.add (num (ids::output, "Output", -12.0f, 24.0f, 0.0f, "dB", 1));
    l.add (num (ids::mix, "Mix", 0.0f, 100.0f, 100.0f, "%", 0));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { ids::bypass, 1 }, "Bypass", false));
    return l;
}

MasterCompProcessor::MasterCompProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "XazaMasterComp", createLayout())
{
    bypassParam = dynamic_cast<AudioParameterBool*> (state.getParameter (ids::bypass));
}

bool MasterCompProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo()) return false;
    return layouts.getMainInputChannelSet() == out;
}

xaza::mst::Params MasterCompProcessor::readParams() const
{
    auto v = [this] (const char* id) { return state.getRawParameterValue (id)->load(); };
    xaza::mst::Params p;
    p.thresholdDb = v (ids::threshold);
    p.ratio = v (ids::ratio);
    p.kneeDb = v (ids::knee);
    p.attackMs = v (ids::attack);
    p.peakReleaseMs = v (ids::peakRel);
    p.rmsReleaseMs = v (ids::rmsRel);
    p.crestDb = v (ids::crest);
    p.link = v (ids::link) * 0.01;
    p.outputDb = v (ids::output);
    p.mix = v (ids::mix) * 0.01;
    return p;
}

double MasterCompProcessor::staticCurveDb (double levelDb) const
{
    const auto p = readParams();
    return xaza::mst::steadyOutputDb (levelDb, p);
}

void MasterCompProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    const int chans = jmax (1, getTotalNumOutputChannels());
    engine.prepare (sampleRate, jmax (16, samplesPerBlock), chans);
    engine.snapParams (readParams());
    setLatencySamples (0);
    bypassMix.prepare (sampleRate, 0.02, bypassParam->get() ? 1.0 : 0.0);
    for (auto& d : dryScratch) d.assign ((size_t) jmax (16, samplesPerBlock), 0.0f);
    historyInterval = jmax (64, (int) (sampleRate / 60.0));
}

void MasterCompProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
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

const std::vector<MasterCompProcessor::FactoryPreset>& MasterCompProcessor::factoryPresets()
{
    // threshold dB, ratio, knee dB, attack ms, peak release ms, RMS release ms, crest dB, link %, output dB, mix %
    auto pr = [] (const char* name, float th, float ra, float kn, float at, float pk, float rm, float cr, float li, float out, float mx)
    { return FactoryPreset { name, { { "threshold", th }, { "ratio", ra }, { "knee", kn }, { "attack", at }, { "peakRelease", pk }, { "rmsRelease", rm },
                                     { "crest", cr }, { "link", li }, { "output", out }, { "mix", mx } } }; };
    static const std::vector<FactoryPreset> presets {
        pr ("Init",                 -18, 2.0,  6, 10,  80,  400, 12, 100, 0, 100),
        pr ("Gentle Master Glue",   -20, 1.5, 12, 30, 120,  600, 15, 100, 1, 100),
        pr ("RMS Leveler",          -24, 2.0, 18, 40, 200, 1200, 24, 100, 2, 100),
        pr ("Peak Tamer",           -10, 4.0,  4,  1,  40,  300,  3, 100, 0, 100),
        pr ("Wide Mix Breathe",     -20, 2.0,  9, 15,  90,  500, 12,  50, 1, 100),
        pr ("Acoustic Transparent", -22, 1.4, 20, 25, 150,  800, 18, 100, 1, 100),
        pr ("Dense Pop Bus",        -24, 3.0,  6,  5,  60,  250,  8, 100, 3, 100),
        pr ("Parallel Body",        -32, 4.0, 10, 10, 100,  500, 10, 100, 4,  35),
    };
    return presets;
}

void MasterCompProcessor::applyFactoryPreset (int index)
{
    const auto& list = factoryPresets();
    if (index < 0 || index >= (int) list.size()) return;
    for (const auto& [id, value] : list[(size_t) index].values)
        if (auto* p = state.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void MasterCompProcessor::getStateInformation (MemoryBlock& destData)
{
    auto s = state.copyState();
    s.setProperty ("formatVersion", 1, nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, destData);
}

void MasterCompProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (state.state.getType()))
            state.replaceState (ValueTree::fromXml (*xml));
}

AudioProcessorEditor* MasterCompProcessor::createEditor() { return new MasterCompEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new MasterCompProcessor(); }
