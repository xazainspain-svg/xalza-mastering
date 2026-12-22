#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;

namespace ids
{
    static const char* threshold = "threshold"; static const char* ratio = "ratio";   static const char* knee = "knee";
    static const char* attack = "attack";       static const char* release = "release"; static const char* mode = "mode";
    static const char* scHpf = "scHpf";         static const char* stereo = "stereo";   static const char* output = "output";
    static const char* mix = "mix";             static const char* bypass = "bypass";
}

AudioProcessorValueTreeState::ParameterLayout MultimodeCompProcessor::createLayout()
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
    l.add (num (ids::threshold, "Threshold", -40.0f, 0.0f, -18.0f, "dB", 1));
    l.add (num (ids::ratio, "Ratio", 1.0f, 10.0f, 2.0f, ":1", 2, 3.0f));
    l.add (num (ids::knee, "Knee", 0.0f, 18.0f, 6.0f, "dB", 1));
    l.add (num (ids::attack, "Attack", 0.05f, 100.0f, 10.0f, "ms", 2, 10.0f));
    l.add (num (ids::release, "Release", 10.0f, 2000.0f, 150.0f, "ms", 0, 150.0f));
    l.add (choice (ids::mode, "Mode", { "Clean", "Program", "Smooth" }, 0));
    {
        NormalisableRange<float> r (0.0f, 500.0f, 1.0f); r.setSkewForCentre (100.0f);
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { ids::scHpf, 1 }, "SC HPF", r, 0.0f,
                   AudioParameterFloatAttributes().withLabel ("Hz").withStringFromValueFunction ([] (float v, int) { return v < 20.0f ? String ("Off") : String ((int) v) + " Hz"; })));
    }
    l.add (choice (ids::stereo, "Stereo", { "Link", "M/S", "Dual" }, 0));
    l.add (num (ids::output, "Output", -12.0f, 24.0f, 0.0f, "dB", 1));
    l.add (num (ids::mix, "Mix", 0.0f, 100.0f, 100.0f, "%", 0));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { ids::bypass, 1 }, "Bypass", false));
    return l;
}

MultimodeCompProcessor::MultimodeCompProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "XazaMultimodeComp", createLayout())
{
    bypassParam = dynamic_cast<AudioParameterBool*> (state.getParameter (ids::bypass));
}

bool MultimodeCompProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo()) return false;
    return layouts.getMainInputChannelSet() == out;
}

xaza::mmc::Params MultimodeCompProcessor::readParams() const
{
    auto v = [this] (const char* id) { return state.getRawParameterValue (id)->load(); };
    xaza::mmc::Params p;
    p.thresholdDb = v (ids::threshold);
    p.ratio = v (ids::ratio);
    p.kneeDb = v (ids::knee);
    p.attackMs = v (ids::attack);
    p.releaseMs = v (ids::release);
    p.mode = (xaza::mmc::Mode) juce::jlimit (0, 2, (int) v (ids::mode));
    p.sidechainHpfHz = v (ids::scHpf);
    p.stereo = (xaza::mmc::Stereo) juce::jlimit (0, 2, (int) v (ids::stereo));
    p.outputDb = v (ids::output);
    p.mix = v (ids::mix) * 0.01;
    return p;
}

double MultimodeCompProcessor::staticCurveDb (double levelDb) const
{
    const auto p = readParams();
    return xaza::mmc::steadyOutputDb (levelDb, p);
}

void MultimodeCompProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    const int chans = jmax (1, getTotalNumOutputChannels());
    engine.prepare (sampleRate, jmax (16, samplesPerBlock), chans);
    engine.snapParams (readParams());
    setLatencySamples (0);
    bypassMix.prepare (sampleRate, 0.02, bypassParam->get() ? 1.0 : 0.0);
    for (auto& d : dryScratch) d.assign ((size_t) jmax (16, samplesPerBlock), 0.0f);
    historyInterval = jmax (64, (int) (sampleRate / 60.0));
}

void MultimodeCompProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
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

const std::vector<MultimodeCompProcessor::FactoryPreset>& MultimodeCompProcessor::factoryPresets()
{
    // threshold dB, ratio, knee dB, attack ms, release ms, mode (0 Clean / 1 Program / 2 Smooth), SC HPF Hz (0 off), stereo (0 Link / 1 M-S / 2 Dual), output dB, mix %
    auto pr = [] (const char* name, float th, float ra, float kn, float at, float re, float mo, float hp, float st, float out, float mx)
    { return FactoryPreset { name, { { "threshold", th }, { "ratio", ra }, { "knee", kn }, { "attack", at }, { "release", re }, { "mode", mo },
                                     { "scHpf", hp }, { "stereo", st }, { "output", out }, { "mix", mx } } }; };
    static const std::vector<FactoryPreset> presets {
        pr ("Init",                -18, 2.0,  6, 10, 150, 0,   0, 0, 0, 100),
        pr ("Master Clean 1.5:1",  -20, 1.5, 12, 30, 200, 0,  80, 0, 1, 100),
        pr ("Master Program",      -22, 2.0, 10, 20, 150, 1,  60, 0, 2, 100),
        pr ("Smooth Low End",      -20, 2.5,  8, 15, 120, 2, 120, 0, 2, 100),
        pr ("M/S Side Control",    -26, 3.0,  6, 10, 100, 0,   0, 1, 0, 100),
        pr ("Dual Mono Leveler",   -24, 2.0, 12, 25, 300, 1,   0, 2, 2, 100),
        pr ("Bus Punch Program",   -20, 4.0,  4, 30, 100, 1,  90, 0, 3, 100),
        pr ("Parallel Smooth",     -34, 6.0,  6,  2, 200, 2,   0, 0, 6,  40),
    };
    return presets;
}

void MultimodeCompProcessor::applyFactoryPreset (int index)
{
    const auto& list = factoryPresets();
    if (index < 0 || index >= (int) list.size()) return;
    for (const auto& [id, value] : list[(size_t) index].values)
        if (auto* p = state.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void MultimodeCompProcessor::getStateInformation (MemoryBlock& destData)
{
    auto s = state.copyState();
    s.setProperty ("formatVersion", 1, nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, destData);
}

void MultimodeCompProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (state.state.getType()))
            state.replaceState (ValueTree::fromXml (*xml));
}

AudioProcessorEditor* MultimodeCompProcessor::createEditor() { return new MultimodeCompEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new MultimodeCompProcessor(); }
