#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;
using xaza::mtt::Params;

AudioProcessorValueTreeState::ParameterLayout MultitrackTapeProcessor::createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout l;
    auto num = [] (const String& id, const String& name, NormalisableRange<float> r, float def, const String& unit, int decimals)
    {
        return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def,
                   AudioParameterFloatAttributes().withLabel (unit)
                       .withStringFromValueFunction ([unit, decimals] (float v, int) { return String (v, decimals) + (unit.isEmpty() ? "" : " " + unit); }));
    };
    l.add (num ("input", "Input Drive", NormalisableRange<float> (-12.0f, 18.0f, 0.01f), 0.0f, "dB", 1));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "speed", 1 }, "Speed", StringArray { "7.5 ips", "15 ips", "30 ips" }, 1));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "standard", 1 }, "EQ Standard", StringArray { "NAB", "CCIR" }, 0));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "calibration", 1 }, "Calibration", StringArray { "+0 dB", "+3 dB", "+6 dB", "+9 dB" }, 1));
    l.add (num ("mix", "Mix", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f, "%", 0));
    l.add (num ("output", "Output", NormalisableRange<float> (-12.0f, 12.0f, 0.01f), 0.0f, "dB", 1));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "bypass", 1 }, "Bypass", false));
    return l;
}

MultitrackTapeProcessor::MultitrackTapeProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "XazaMultitrackTape", createLayout())
{
    bypassParam = dynamic_cast<AudioParameterBool*> (state.getParameter ("bypass"));
}

bool MultitrackTapeProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo()) return false;
    return layouts.getMainInputChannelSet() == out;
}

Params MultitrackTapeProcessor::readParams() const
{
    auto v = [this] (const String& id) { return state.getRawParameterValue (id)->load(); };
    Params p;
    p.inputDb = v ("input"); p.mix = v ("mix") / 100.0;
    p.speed = (xaza::mtt::Speed) jlimit (0, 2, (int) v ("speed"));
    p.standard = (xaza::mtt::Standard) jlimit (0, 1, (int) v ("standard"));
    p.calibration = jlimit (0, 3, (int) v ("calibration"));
    p.outputDb = v ("output");
    return p;
}

void MultitrackTapeProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, jmax (16, samplesPerBlock), jmax (1, getTotalNumOutputChannels()));
    engine.snapParams (readParams());
    setLatencySamples (engine.latency());
    bypassDelay.prepare (2, engine.latency()); bypassDelay.setDelay (engine.latency());
    bypassMix.prepare (sampleRate, 0.02, bypassParam->get() ? 1.0 : 0.0);
    for (auto& d : dryScratch) d.assign ((size_t) jmax (16, samplesPerBlock), 0.0f);
}

void MultitrackTapeProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    const xazaui::VisualTap::Block visualBlock (visualTap, buffer);
    juce::ScopedNoDenormals noDenormals;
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
}

const std::vector<MultitrackTapeProcessor::FactoryPreset>& MultitrackTapeProcessor::factoryPresets()
{
    // input dB, speed (0 = 7.5, 1 = 15, 2 = 30 ips), standard (0 NAB, 1 CCIR), calibration (0..3 = +0..+9 dB), mix %, output dB
    struct P { const char* name; float in, sp, st, cal, mix, out; };
    static const P list[] = {
        { "Init",               0,  1, 0, 1, 100, 0 },
        { "15 NAB Clean",       -3, 1, 0, 0, 100, 0 },
        { "15 CCIR Warm",       3,  1, 1, 2, 100, 0 },
        { "30 Hi-Fi",           0,  2, 0, 1, 100, 0 },
        { "7.5 Lo-Fi",          6,  0, 1, 2, 100, -1.0f },
        { "Hot Calibration",    3,  1, 0, 3, 100, -1.5f },
        { "Drum Bus Tape",      9,  1, 0, 2, 60,  -1.0f },
        { "Parallel Sat",       15, 0, 0, 3, 35,  0 },
    };
    static const std::vector<FactoryPreset> presets = []
    {
        std::vector<FactoryPreset> v;
        for (const auto& p : list)
            v.push_back ({ p.name, { { "input", p.in }, { "speed", p.sp }, { "standard", p.st }, { "calibration", p.cal }, { "mix", p.mix }, { "output", p.out } } });
        return v;
    }();
    return presets;
}

void MultitrackTapeProcessor::applyFactoryPreset (int index)
{
    const auto& list = factoryPresets();
    if (index < 0 || index >= (int) list.size()) return;
    for (const auto& [id, value] : list[(size_t) index].values)
        if (auto* p = state.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void MultitrackTapeProcessor::getStateInformation (MemoryBlock& destData)
{
    auto s = state.copyState();
    s.setProperty ("formatVersion", 1, nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, destData);
}

void MultitrackTapeProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (state.state.getType()))
            state.replaceState (ValueTree::fromXml (*xml));
}

AudioProcessorEditor* MultitrackTapeProcessor::createEditor() { return new MultitrackTapeEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new MultitrackTapeProcessor(); }
