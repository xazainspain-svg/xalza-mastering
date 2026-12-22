#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;

namespace ids
{
    static const char* s1On = "s1On";       static const char* s1Thr = "s1Threshold"; static const char* s2On = "s2On";
    static const char* s2Thr = "s2Threshold"; static const char* s2Ratio = "s2Ratio"; static const char* s2Att = "s2Attack";
    static const char* s2Rel = "s2Release"; static const char* colour = "colour";     static const char* stereo = "stereo";
    static const char* output = "output";   static const char* mix = "mix";           static const char* bypass = "bypass";
}

AudioProcessorValueTreeState::ParameterLayout DualStageCompProcessor::createLayout()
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
    auto toggle = [] (const char* id, const char* name, bool def) { return std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def); };
    l.add (toggle (ids::s1On, "Stage 1 On", true));
    l.add (num (ids::s1Thr, "Stage 1 Threshold", -40.0f, 0.0f, -20.0f, "dB", 1));
    l.add (toggle (ids::s2On, "Stage 2 On", true));
    l.add (num (ids::s2Thr, "Stage 2 Threshold", -40.0f, 0.0f, -14.0f, "dB", 1));
    l.add (choice (ids::s2Ratio, "Stage 2 Ratio", { "1.2:1", "1.5:1", "2:1", "3:1", "4:1", "6:1" }, 2));
    l.add (num (ids::s2Att, "Stage 2 Attack", 0.1f, 30.0f, 3.0f, "ms", 1, 3.0f));
    l.add (num (ids::s2Rel, "Stage 2 Release", 50.0f, 2000.0f, 200.0f, "ms", 0, 300.0f));
    l.add (choice (ids::colour, "Colour", { "Clean", "Warm", "Iron" }, 0));
    l.add (choice (ids::stereo, "Stereo", { "Link", "M/S" }, 0));
    l.add (num (ids::output, "Output", -12.0f, 24.0f, 0.0f, "dB", 1));
    l.add (num (ids::mix, "Mix", 0.0f, 100.0f, 100.0f, "%", 0));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { ids::bypass, 1 }, "Bypass", false));
    return l;
}

DualStageCompProcessor::DualStageCompProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "XazaDualStageComp", createLayout())
{
    bypassParam = dynamic_cast<AudioParameterBool*> (state.getParameter (ids::bypass));
}

bool DualStageCompProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo()) return false;
    return layouts.getMainInputChannelSet() == out;
}

xaza::dst::Params DualStageCompProcessor::readParams() const
{
    auto v = [this] (const char* id) { return state.getRawParameterValue (id)->load(); };
    xaza::dst::Params p;
    p.stage1On = v (ids::s1On) > 0.5f;
    p.stage1ThresholdDb = v (ids::s1Thr);
    p.stage2On = v (ids::s2On) > 0.5f;
    p.stage2ThresholdDb = v (ids::s2Thr);
    p.stage2RatioIndex = jlimit (0, 5, (int) v (ids::s2Ratio));
    p.stage2AttackMs = v (ids::s2Att);
    p.stage2ReleaseMs = v (ids::s2Rel);
    p.colour = (xaza::dst::Colour) jlimit (0, 2, (int) v (ids::colour));
    p.stereo = (xaza::dst::Stereo) jlimit (0, 1, (int) v (ids::stereo));
    p.outputDb = v (ids::output);
    p.mix = v (ids::mix) * 0.01;
    return p;
}

double DualStageCompProcessor::staticCurveDb (double levelDb) const
{
    const auto p = readParams();
    return xaza::dst::steadyOutputDb (levelDb, p);
}

void DualStageCompProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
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

void DualStageCompProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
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

const std::vector<DualStageCompProcessor::FactoryPreset>& DualStageCompProcessor::factoryPresets()
{
    // stage 1 on, threshold dB; stage 2 on, threshold dB, ratio (0 1.2 .. 5 6:1), attack ms, release ms; colour (0 Clean / 1 Warm / 2 Iron), stereo (0 Link / 1 M-S), output dB, mix %
    auto pr = [] (const char* name, float o1, float t1, float o2, float t2, float ra, float at, float re, float co, float st, float out, float mx)
    { return FactoryPreset { name, { { "s1On", o1 }, { "s1Threshold", t1 }, { "s2On", o2 }, { "s2Threshold", t2 }, { "s2Ratio", ra }, { "s2Attack", at },
                                     { "s2Release", re }, { "colour", co }, { "stereo", st }, { "output", out }, { "mix", mx } } }; };
    static const std::vector<FactoryPreset> presets {
        pr ("Init",                1, -20, 1, -14, 2,  3, 200, 0, 0, 0, 100),
        pr ("Master Two Stage",    1, -22, 1, -12, 1, 10, 300, 0, 0, 1, 100),
        pr ("Slow Glue Only",      1, -24, 0, -14, 2,  3, 200, 0, 0, 2, 100),
        pr ("Peak Catch Only",     0, -20, 1, -10, 4,  0.5, 120, 0, 0, 0, 100),
        pr ("Warm Master",         1, -20, 1, -12, 1,  8, 250, 1, 0, 1, 100),
        pr ("Iron Bus",            1, -18, 1, -14, 3,  3, 150, 2, 0, 2, 100),
        pr ("M/S Wide Master",     1, -22, 1, -14, 2,  5, 250, 0, 1, 1, 100),
        pr ("Parallel Dense",      1, -32, 1, -26, 5,  1, 100, 1, 0, 6,  40),
    };
    return presets;
}

void DualStageCompProcessor::applyFactoryPreset (int index)
{
    const auto& list = factoryPresets();
    if (index < 0 || index >= (int) list.size()) return;
    for (const auto& [id, value] : list[(size_t) index].values)
        if (auto* p = state.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void DualStageCompProcessor::getStateInformation (MemoryBlock& destData)
{
    auto s = state.copyState();
    s.setProperty ("formatVersion", 1, nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, destData);
}

void DualStageCompProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (state.state.getType()))
            state.replaceState (ValueTree::fromXml (*xml));
}

AudioProcessorEditor* DualStageCompProcessor::createEditor() { return new DualStageCompEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new DualStageCompProcessor(); }
