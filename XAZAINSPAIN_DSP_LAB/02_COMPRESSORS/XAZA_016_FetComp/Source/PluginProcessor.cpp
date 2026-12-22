#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;

namespace ids
{
    static const char* input = "input";     static const char* output = "output"; static const char* ratio = "ratio";
    static const char* attack = "attack";   static const char* release = "release"; static const char* color = "color";
    static const char* mix = "mix";         static const char* bypass = "bypass";
}

namespace steps
{
    static const float ratios[] = { 4.0f, 8.0f, 12.0f, 20.0f, 0.0f };   // 0 = All
}

AudioProcessorValueTreeState::ParameterLayout FetCompProcessor::createLayout()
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
    l.add (num (ids::input, "Input", 0.0f, 36.0f, 0.0f, "dB", 1));
    l.add (num (ids::output, "Output", -24.0f, 24.0f, 0.0f, "dB", 1));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { ids::ratio, 1 }, "Ratio", StringArray { "4:1", "8:1", "12:1", "20:1", "All" }, 0));
    l.add (num (ids::attack, "Attack", 20.0f, 800.0f, 200.0f, "us", 0, 200.0f));
    l.add (num (ids::release, "Release", 50.0f, 1100.0f, 300.0f, "ms", 0, 300.0f));
    l.add (num (ids::color, "Color", 0.0f, 100.0f, 0.0f, "%", 0));
    l.add (num (ids::mix, "Mix", 0.0f, 100.0f, 100.0f, "%", 0));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { ids::bypass, 1 }, "Bypass", false));
    return l;
}

FetCompProcessor::FetCompProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "XazaFetComp", createLayout())
{
    bypassParam = dynamic_cast<AudioParameterBool*> (state.getParameter (ids::bypass));
}

bool FetCompProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo()) return false;
    return layouts.getMainInputChannelSet() == out;
}

xaza::fet::Params FetCompProcessor::readParams() const
{
    auto v = [this] (const char* id) { return state.getRawParameterValue (id)->load(); };
    xaza::fet::Params p;
    p.inputDb = v (ids::input);
    p.outputDb = v (ids::output);
    p.ratio = steps::ratios[jlimit (0, 4, (int) v (ids::ratio))];
    p.attackUs = v (ids::attack);
    p.releaseMs = v (ids::release);
    p.color = v (ids::color);
    p.mix = v (ids::mix) * 0.01;
    return p;
}

double FetCompProcessor::staticCurveDb (double levelDb) const
{
    const auto p = readParams();
    return xaza::fet::steadyOutputDb (levelDb, p);
}

void FetCompProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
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

void FetCompProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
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

const std::vector<FetCompProcessor::FactoryPreset>& FetCompProcessor::factoryPresets()
{
    // input dB, output dB, ratio (0 4:1 / 1 8:1 / 2 12:1 / 3 20:1 / 4 All), attack us, release ms, color %, mix %
    auto pr = [] (const char* name, float in, float out, float ra, float at, float re, float co, float mx)
    { return FactoryPreset { name, { { "input", in }, { "output", out }, { "ratio", ra }, { "attack", at }, { "release", re }, { "color", co }, { "mix", mx } } }; };
    static const std::vector<FactoryPreset> presets {
        pr ("Init",                     0,  0, 0, 200,  300,  0, 100),
        pr ("Vocal Forward 4:1",        2,  3, 0, 300,  150, 15, 100),
        pr ("Vocal Aggressive 8:1",     8,  0, 1, 100,   80, 30, 100),
        pr ("Drum Room All",           10,  4, 4,  20,  100, 50, 100),
        pr ("Parallel Drums All",      14,  6, 4,  50,  200, 40,  40),
        pr ("Bass Even 4:1",            4,  2, 0, 800,  400, 20, 100),
        pr ("Snare Snap 12:1",          6,  2, 2, 800,   60,  0, 100),
        pr ("Peak Catcher 20:1",        0,  0, 3,  20,  150,  0, 100),
    };
    return presets;
}

void FetCompProcessor::applyFactoryPreset (int index)
{
    const auto& list = factoryPresets();
    if (index < 0 || index >= (int) list.size()) return;
    for (const auto& [id, value] : list[(size_t) index].values)
        if (auto* p = state.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void FetCompProcessor::getStateInformation (MemoryBlock& destData)
{
    auto s = state.copyState();
    s.setProperty ("formatVersion", 1, nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, destData);
}

void FetCompProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (state.state.getType()))
            state.replaceState (ValueTree::fromXml (*xml));
}

AudioProcessorEditor* FetCompProcessor::createEditor() { return new FetCompEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new FetCompProcessor(); }
