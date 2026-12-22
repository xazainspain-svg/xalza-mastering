#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;
using namespace xaza::reso;

AudioProcessorValueTreeState::ParameterLayout ResonanceSuppressorProcessor::createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout l;
    auto num = [] (const String& id, const String& name, float lo, float hi, float def, const char* unit, int decimals, float centre = 0.0f)
    {
        NormalisableRange<float> r (lo, hi, 0.01f);
        if (centre > 0.0f) r.setSkewForCentre (centre);
        const String u (unit);
        return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def,
                                                      AudioParameterFloatAttributes().withLabel (u)
                                                          .withStringFromValueFunction ([u, decimals] (float v, int) { return String (v, decimals) + (u.isEmpty() ? "" : " " + u); }));
    };
    l.add (num ("depth", "Depth", 0.0f, 24.0f, 6.0f, "dB", 1));
    l.add (num ("amount", "Amount", 0.0f, 100.0f, 75.0f, "%", 0));
    l.add (num ("selectivity", "Selectivity", 0.0f, 24.0f, 6.0f, "dB", 1));
    l.add (num ("width", "Width", 0.25f, 3.0f, 1.0f, "oct", 2, 1.0f));
    l.add (num ("attack", "Attack", 1.0f, 100.0f, 5.0f, "ms", 1, 10.0f));
    l.add (num ("release", "Release", 10.0f, 1000.0f, 80.0f, "ms", 0, 100.0f));
    l.add (num ("low", "Low", 20.0f, 20000.0f, 100.0f, "Hz", 0, 1000.0f));
    l.add (num ("high", "High", 20.0f, 20000.0f, 16000.0f, "Hz", 0, 1000.0f));
    l.add (num ("tilt", "Tilt", -6.0f, 6.0f, 0.0f, "dB/oct", 1));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "detection", 1 }, "Detection", StringArray { "Stereo", "Mid/Side", "Mid only", "Side only" }, 0));
    l.add (num ("mix", "Mix", 0.0f, 100.0f, 100.0f, "%", 0));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "delta", 1 }, "Delta", false));
    l.add (num ("output", "Output", -24.0f, 12.0f, 0.0f, "dB", 1));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "bypass", 1 }, "Bypass", false));
    return l;
}

ResonanceSuppressorProcessor::ResonanceSuppressorProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "XazaResonanceSuppressor", createLayout())
{
    bypassParam = dynamic_cast<AudioParameterBool*> (state.getParameter ("bypass"));
    setLatencySamples (Engine::fftSizeFor (48000.0));   // until prepareToPlay gives the real rate
}

bool ResonanceSuppressorProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo()) return false;
    return layouts.getMainInputChannelSet() == out;
}

Params ResonanceSuppressorProcessor::readParams() const
{
    auto v = [this] (const String& id) { return state.getRawParameterValue (id)->load(); };
    Params p;
    p.depthDb = v ("depth");
    p.amount = v ("amount") * 0.01;
    p.selectivityDb = v ("selectivity");
    p.widthOct = v ("width");
    p.attackMs = v ("attack");
    p.releaseMs = v ("release");
    p.lowHz = v ("low");
    p.highHz = std::max (v ("high"), v ("low") * 1.2f);
    p.tiltDbOct = v ("tilt");
    p.detection = (Detection) jlimit (0, 3, (int) v ("detection"));
    p.mix = v ("mix") * 0.01;
    p.delta = v ("delta") > 0.5f;
    p.outputDb = v ("output");
    return p;
}

void ResonanceSuppressorProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    const int chans = jmax (1, getTotalNumOutputChannels());
    engine.prepare (sampleRate, chans);
    engine.snapParams (readParams());
    setLatencySamples (engine.latency());
    bypassDelay.prepare (chans, engine.latency());
    bypassDelay.setDelay (engine.latency());
    bypassMix.prepare (sampleRate, 0.02, bypassParam->get() ? 1.0 : 0.0);
    for (auto& d : dryScratch) d.assign ((size_t) jmax (16, samplesPerBlock), 0.0f);
}

void ResonanceSuppressorProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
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

const std::vector<ResonanceSuppressorProcessor::FactoryPreset>& ResonanceSuppressorProcessor::factoryPresets()
{
    // depth dB, amount %, selectivity dB, width oct, attack ms, release ms, low Hz, high Hz, tilt, detection
    auto pr = [] (const char* name, float d, float am, float se, float wi, float at, float re, float lo, float hi, float ti, float det)
    { return FactoryPreset { name, { { "depth", d }, { "amount", am }, { "selectivity", se }, { "width", wi }, { "attack", at }, { "release", re },
                                     { "low", lo }, { "high", hi }, { "tilt", ti }, { "detection", det }, { "mix", 100.0f }, { "delta", 0.0f }, { "output", 0.0f } } }; };
    static const std::vector<FactoryPreset> presets {
        pr ("Init",                    6,  75, 6,  1.0f, 5,  80,  100, 16000, 0,  0),
        pr ("Master Gentle",           3,  50, 8,  1.0f, 10, 150, 150, 14000, 0,  0),
        pr ("Vocal Harshness",         8,  80, 5,  0.75f, 3, 60,  1500, 9000, 1, 0),
        pr ("Vocal Mud (Low-Mid)",     6,  70, 5,  1.0f, 10, 120, 150, 800,  -1, 0),
        pr ("Sibilance Tamer",         10, 90, 4,  0.5f, 1,  40,  4000, 12000, 0, 0),
        pr ("Guitar Fizz",             6,  75, 6,  0.75f, 4, 80,  2500, 10000, 2, 0),
        pr ("Room Ring (Narrow)",      12, 90, 8,  0.4f, 20, 300, 100, 2000, 0,  0),
        pr ("Bus Smooth (M/S)",        4,  60, 7,  1.0f, 8,  120, 200, 14000, 0,  1),
        pr ("Wide Side Sheen Control", 6,  75, 6,  1.0f, 5,  80,  3000, 16000, 1, 3),
    };
    return presets;
}

void ResonanceSuppressorProcessor::applyFactoryPreset (int index)
{
    const auto& list = factoryPresets();
    if (index < 0 || index >= (int) list.size()) return;
    for (const auto& [id, value] : list[(size_t) index].values)
        if (auto* p = state.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void ResonanceSuppressorProcessor::getStateInformation (MemoryBlock& destData)
{
    auto s = state.copyState();
    s.setProperty ("formatVersion", 1, nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, destData);
}

void ResonanceSuppressorProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (state.state.getType()))
            state.replaceState (ValueTree::fromXml (*xml));
}

AudioProcessorEditor* ResonanceSuppressorProcessor::createEditor() { return new ResonanceSuppressorEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ResonanceSuppressorProcessor(); }
