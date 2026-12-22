#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;

namespace ids
{
    static const char* threshold = "threshold"; static const char* ratio = "ratio";   static const char* attack = "attack";
    static const char* release = "release";     static const char* scHpf = "scHpf";   static const char* colour = "colour";
    static const char* stereo = "stereo";       static const char* output = "output"; static const char* mix = "mix";
    static const char* bypass = "bypass";
}

AudioProcessorValueTreeState::ParameterLayout TubeOptoCompProcessor::createLayout()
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
    l.add (num (ids::threshold, "Threshold", -40.0f, 0.0f, -20.0f, "dB", 1));
    l.add (num (ids::ratio, "Ratio", 1.5f, 10.0f, 3.0f, ":1", 1, 3.0f));
    l.add (num (ids::attack, "Attack", 0.5f, 300.0f, 20.0f, "ms", 1, 20.0f));
    l.add (num (ids::release, "Release", 50.0f, 5000.0f, 300.0f, "ms", 0, 400.0f));
    {
        NormalisableRange<float> r (0.0f, 300.0f, 1.0f); r.setSkewForCentre (80.0f);
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { ids::scHpf, 1 }, "SC HPF", r, 0.0f,
                   AudioParameterFloatAttributes().withLabel ("Hz").withStringFromValueFunction ([] (float v, int) { return v < 20.0f ? String ("Off") : String ((int) v) + " Hz"; })));
    }
    l.add (num (ids::colour, "Colour", 0.0f, 100.0f, 0.0f, "%", 0));
    l.add (choice (ids::stereo, "Stereo", { "Link", "M/S" }, 0));
    l.add (num (ids::output, "Output", -12.0f, 24.0f, 0.0f, "dB", 1));
    l.add (num (ids::mix, "Mix", 0.0f, 100.0f, 100.0f, "%", 0));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { ids::bypass, 1 }, "Bypass", false));
    return l;
}

TubeOptoCompProcessor::TubeOptoCompProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "XazaTubeOptoComp", createLayout())
{
    bypassParam = dynamic_cast<AudioParameterBool*> (state.getParameter (ids::bypass));
}

bool TubeOptoCompProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo()) return false;
    return layouts.getMainInputChannelSet() == out;
}

xaza::tub::Params TubeOptoCompProcessor::readParams() const
{
    auto v = [this] (const char* id) { return state.getRawParameterValue (id)->load(); };
    xaza::tub::Params p;
    p.thresholdDb = v (ids::threshold);
    p.ratio = v (ids::ratio);
    p.attackMs = v (ids::attack);
    p.releaseMs = v (ids::release);
    p.sidechainHpfHz = v (ids::scHpf);
    p.colour = v (ids::colour) * 0.01;
    p.stereo = (xaza::tub::Stereo) jlimit (0, 1, (int) v (ids::stereo));
    p.outputDb = v (ids::output);
    p.mix = v (ids::mix) * 0.01;
    return p;
}

double TubeOptoCompProcessor::staticCurveDb (double levelDb) const
{
    const auto p = readParams();
    return xaza::tub::steadyOutputDb (levelDb, p);
}

void TubeOptoCompProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    const int chans = jmax (1, getTotalNumOutputChannels());
    engine.prepare (sampleRate, jmax (16, samplesPerBlock), chans);
    engine.snapParams (readParams());
    setLatencySamples (engine.latency());
    bypassDelay.prepare (2, engine.latency());
    bypassDelay.setDelay (engine.latency());
    bypassMix.prepare (sampleRate, 0.02, bypassParam->get() ? 1.0 : 0.0);
    for (auto& d : dryScratch) d.assign ((size_t) jmax (16, samplesPerBlock), 0.0f);
    historyInterval = jmax (64, (int) (sampleRate / 60.0));
}

void TubeOptoCompProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    const xazaui::VisualTap::Block visualBlock (visualTap, buffer);
    ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples(), chans = jmin (2, buffer.getNumChannels());
    for (int c = getTotalNumInputChannels(); c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, n);
    if (n == 0) return;

    bypassMix.setTarget (bypassParam->get() ? 1.0 : 0.0);
    const bool bypassActive = bypassMix.isSmoothing() || bypassMix.getCurrent() > 0.0;
    if ((int) dryScratch[0].size() < n)
        for (auto& d : dryScratch) d.resize ((size_t) n);   // only if the host exceeds the announced block size
    for (int c = 0; c < chans; ++c)   // dry path delayed by the engine latency (always run, so the line stays current)
    {
        const float* src = buffer.getReadPointer (c);
        for (int i = 0; i < n; ++i) dryScratch[(size_t) c][(size_t) i] = bypassDelay.process (c, src[i]);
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

const std::vector<TubeOptoCompProcessor::FactoryPreset>& TubeOptoCompProcessor::factoryPresets()
{
    // threshold dB, ratio, attack ms, release ms, SC HPF Hz (0 off), colour %, stereo (0 Link / 1 M-S), output dB, mix %
    auto pr = [] (const char* name, float th, float ra, float at, float re, float hp, float co, float st, float out, float mx)
    { return FactoryPreset { name, { { "threshold", th }, { "ratio", ra }, { "attack", at }, { "release", re }, { "scHpf", hp },
                                     { "colour", co }, { "stereo", st }, { "output", out }, { "mix", mx } } }; };
    static const std::vector<FactoryPreset> presets {
        pr ("Init",                -20, 3.0,  20,  300,   0,  0, 0, 0, 100),
        pr ("Gentle Master Opto",  -22, 2.0,  30,  500,  60, 15, 0, 1, 100),
        pr ("Warm Glue",           -20, 2.5,  20,  400,  80, 40, 0, 2, 100),
        pr ("Slow Leveler",        -26, 3.0,  60, 1500,   0, 10, 0, 3, 100),
        pr ("Vocal Opto",          -24, 4.0,  10,  250, 100, 25, 0, 4, 100),
        pr ("Bass Even",           -20, 3.0,  40,  600,   0, 50, 0, 2, 100),
        pr ("M/S Smooth Master",   -22, 2.0,  25,  500,  60, 15, 1, 1, 100),
        pr ("Parallel Tube Body",  -32, 6.0,   5,  300,   0, 60, 0, 6,  40),
    };
    return presets;
}

void TubeOptoCompProcessor::applyFactoryPreset (int index)
{
    const auto& list = factoryPresets();
    if (index < 0 || index >= (int) list.size()) return;
    for (const auto& [id, value] : list[(size_t) index].values)
        if (auto* p = state.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void TubeOptoCompProcessor::getStateInformation (MemoryBlock& destData)
{
    auto s = state.copyState();
    s.setProperty ("formatVersion", 1, nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, destData);
}

void TubeOptoCompProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (state.state.getType()))
            state.replaceState (ValueTree::fromXml (*xml));
}

AudioProcessorEditor* TubeOptoCompProcessor::createEditor() { return new TubeOptoCompEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new TubeOptoCompProcessor(); }
