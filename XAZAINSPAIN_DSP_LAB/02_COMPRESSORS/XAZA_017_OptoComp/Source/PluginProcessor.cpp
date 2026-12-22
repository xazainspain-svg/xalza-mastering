#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;

namespace ids
{
    static const char* peakred = "peakred"; static const char* gain = "gain"; static const char* mode = "mode";
    static const char* schpf = "schpf";     static const char* mix = "mix";   static const char* bypass = "bypass";
}

namespace steps
{
    static const float hpfHz[] = { 0.0f, 60.0f, 90.0f, 150.0f };
}

AudioProcessorValueTreeState::ParameterLayout OptoCompProcessor::createLayout()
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
    l.add (num (ids::peakred, "Peak Reduction", 0.0f, 100.0f, 30.0f, "%", 0));
    l.add (num (ids::gain, "Gain", 0.0f, 30.0f, 0.0f, "dB", 1));
    l.add (choice (ids::mode, "Mode", { "Compress", "Limit" }, 0));
    l.add (choice (ids::schpf, "Sidechain HPF", { "Off", "60 Hz", "90 Hz", "150 Hz" }, 0));
    l.add (num (ids::mix, "Mix", 0.0f, 100.0f, 100.0f, "%", 0));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { ids::bypass, 1 }, "Bypass", false));
    return l;
}

OptoCompProcessor::OptoCompProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "XazaOptoComp", createLayout())
{
    bypassParam = dynamic_cast<AudioParameterBool*> (state.getParameter (ids::bypass));
}

bool OptoCompProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo()) return false;
    return layouts.getMainInputChannelSet() == out;
}

xaza::opto::Params OptoCompProcessor::readParams() const
{
    auto v = [this] (const char* id) { return state.getRawParameterValue (id)->load(); };
    xaza::opto::Params p;
    p.peakReduction = v (ids::peakred);
    p.gainDb = v (ids::gain);
    p.mode = v (ids::mode) > 0.5f ? xaza::opto::Mode::Limit : xaza::opto::Mode::Compress;
    p.sidechainHpfHz = steps::hpfHz[jlimit (0, 3, (int) v (ids::schpf))];
    p.mix = v (ids::mix) * 0.01;
    return p;
}

double OptoCompProcessor::staticCurveDb (double levelDb) const
{
    const auto p = readParams();
    return xaza::opto::steadyOutputDb (levelDb, p);
}

void OptoCompProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    const int chans = jmax (1, getTotalNumOutputChannels());
    engine.prepare (sampleRate, jmax (16, samplesPerBlock), chans);
    engine.snapParams (readParams());
    setLatencySamples (0);
    bypassMix.prepare (sampleRate, 0.02, bypassParam->get() ? 1.0 : 0.0);
    for (auto& d : dryScratch) d.assign ((size_t) jmax (16, samplesPerBlock), 0.0f);
    historyInterval = jmax (64, (int) (sampleRate / 60.0));
}

void OptoCompProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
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

const std::vector<OptoCompProcessor::FactoryPreset>& OptoCompProcessor::factoryPresets()
{
    // peak reduction %, gain dB, mode (0 Compress / 1 Limit), SC HPF (0 off / 1 60 / 2 90 / 3 150), mix %
    auto pr = [] (const char* name, float red, float gn, float md, float hp, float mx)
    { return FactoryPreset { name, { { "peakred", red }, { "gain", gn }, { "mode", md }, { "schpf", hp }, { "mix", mx } } }; };
    static const std::vector<FactoryPreset> presets {
        pr ("Init",                   30, 0, 0, 0, 100),
        pr ("Vocal Leveler",          45, 4, 0, 1, 100),
        pr ("Bass Smooth",            50, 5, 0, 0, 100),
        pr ("Mix Bus Gentle",         25, 1.5f, 0, 2, 100),
        pr ("Acoustic Guitar Even",   40, 3, 0, 2, 100),
        pr ("Vocal Limit",            55, 5, 1, 1, 100),
        pr ("Parallel Warmth",        70, 8, 0, 2, 45),
        pr ("Drum Room Squash",       80, 10, 1, 0, 60),
    };
    return presets;
}

void OptoCompProcessor::applyFactoryPreset (int index)
{
    const auto& list = factoryPresets();
    if (index < 0 || index >= (int) list.size()) return;
    for (const auto& [id, value] : list[(size_t) index].values)
        if (auto* p = state.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void OptoCompProcessor::getStateInformation (MemoryBlock& destData)
{
    auto s = state.copyState();
    s.setProperty ("formatVersion", 1, nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, destData);
}

void OptoCompProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (state.state.getType()))
            state.replaceState (ValueTree::fromXml (*xml));
}

AudioProcessorEditor* OptoCompProcessor::createEditor() { return new OptoCompEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new OptoCompProcessor(); }
