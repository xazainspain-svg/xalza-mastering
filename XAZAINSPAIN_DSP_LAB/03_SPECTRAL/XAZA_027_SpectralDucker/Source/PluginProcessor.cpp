#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;
using namespace xaza::duck;

AudioProcessorValueTreeState::ParameterLayout SpectralDuckerProcessor::createLayout()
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
    l.add (num ("amount", "Amount", 0.0f, 100.0f, 50.0f, "%", 0));
    l.add (num ("threshold", "Threshold", -80.0f, 0.0f, -50.0f, "dBFS", 1));
    l.add (num ("range", "Range", 0.0f, 24.0f, 9.0f, "dB", 1));
    l.add (num ("attack", "Attack", 1.0f, 200.0f, 10.0f, "ms", 1, 20.0f));
    l.add (num ("release", "Release", 10.0f, 2000.0f, 150.0f, "ms", 0, 200.0f));
    l.add (num ("resolution", "Resolution", 0.33f, 3.0f, 0.67f, "oct", 2, 1.0f));
    l.add (num ("low", "Low", 20.0f, 2000.0f, 60.0f, "Hz", 0, 200.0f));
    l.add (num ("high", "High", 1000.0f, 20000.0f, 16000.0f, "Hz", 0, 6000.0f));
    l.add (num ("mix", "Mix", 0.0f, 100.0f, 100.0f, "%", 0));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "delta", 1 }, "Delta", false));
    l.add (num ("output", "Output", -24.0f, 12.0f, 0.0f, "dB", 1));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "bypass", 1 }, "Bypass", false));
    return l;
}

SpectralDuckerProcessor::SpectralDuckerProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)
                                       .withInput ("Sidechain", AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "XazaSpectralDucker", createLayout())
{
    bypassParam = dynamic_cast<AudioParameterBool*> (state.getParameter ("bypass"));
    setLatencySamples (Engine::fftSizeFor (48000.0));   // until prepareToPlay gives the real rate
}

bool SpectralDuckerProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo()) return false;
    if (layouts.getMainInputChannelSet() != out) return false;
    if (layouts.inputBuses.size() > 1)
    {
        const auto sc = layouts.getChannelSet (true, 1);
        if (! sc.isDisabled() && sc != AudioChannelSet::mono() && sc != AudioChannelSet::stereo()) return false;
    }
    return true;
}

Params SpectralDuckerProcessor::readParams() const
{
    auto v = [this] (const String& id) { return state.getRawParameterValue (id)->load(); };
    Params p;
    p.amount = v ("amount") * 0.01;
    p.thresholdDb = v ("threshold");
    p.rangeDb = v ("range");
    p.attackMs = v ("attack");
    p.releaseMs = v ("release");
    p.resolutionOct = v ("resolution");
    p.lowHz = v ("low");
    p.highHz = std::max (v ("high"), v ("low") * 1.5f);
    p.mix = v ("mix") * 0.01;
    p.delta = v ("delta") > 0.5f;
    p.outputDb = v ("output");
    return p;
}

void SpectralDuckerProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    const int chans = jmax (1, getMainBusNumOutputChannels());
    engine.prepare (sampleRate, chans);
    engine.snapParams (readParams());
    setLatencySamples (engine.latency());
    bypassDelay.prepare (chans, engine.latency());
    bypassDelay.setDelay (engine.latency());
    bypassMix.prepare (sampleRate, 0.02, bypassParam->get() ? 1.0 : 0.0);
    for (auto& d : dryScratch) d.assign ((size_t) jmax (16, samplesPerBlock), 0.0f);
}

void SpectralDuckerProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    const xazaui::VisualTap::Block visualBlock (visualTap, buffer);
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples(), chans = jmin (2, getMainBusNumOutputChannels());
    auto scBus = getBusCount (true) > 1 && getBus (true, 1)->isEnabled() ? getBusBuffer (buffer, true, 1) : AudioBuffer<float>();
    const int scChans = jmin (2, scBus.getNumChannels());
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
    const float* scPtrs[2] = { scChans > 0 ? scBus.getReadPointer (0) : nullptr, scChans > 1 ? scBus.getReadPointer (1) : nullptr };
    engine.process (ptrs, scChans > 0 ? scPtrs : nullptr, scChans, n);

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

const std::vector<SpectralDuckerProcessor::FactoryPreset>& SpectralDuckerProcessor::factoryPresets()
{
    // amount %, threshold dBFS, range dB, attack ms, release ms, resolution oct, low Hz, high Hz
    auto pr = [] (const char* name, float am, float th, float rg, float at, float re, float rs, float lo, float hi)
    { return FactoryPreset { name, { { "amount", am }, { "threshold", th }, { "range", rg }, { "attack", at }, { "release", re }, { "resolution", rs },
                                     { "low", lo }, { "high", hi }, { "mix", 100.0f }, { "delta", 0.0f }, { "output", 0.0f } } }; };
    static const std::vector<FactoryPreset> presets {
        pr ("Init",                     50, -50, 9,  10, 150, 0.67f, 60,  16000),
        pr ("Vocal Pocket (Music Bus)", 50, -45, 6,  10, 200, 1.0f,  150, 12000),
        pr ("Vocal Pocket Strong",      70, -50, 12, 5,  150, 0.67f, 150, 14000),
        pr ("Kick vs Bass",             60, -40, 9,  2,  80,  0.67f, 30,  300),
        pr ("Voice-over on Music",      80, -55, 15, 10, 300, 1.5f,  100, 10000),
        pr ("Lead vs Pads",             40, -50, 6,  20, 250, 1.0f,  200, 8000),
        pr ("Snare Room",               50, -40, 6,  2,  100, 0.67f, 150, 6000),
        pr ("Gentle Wide",              30, -50, 4,  20, 400, 3.0f,  60,  16000),
        pr ("Surgical",                 60, -50, 9,  5,  120, 0.33f, 60,  16000),
    };
    return presets;
}

void SpectralDuckerProcessor::applyFactoryPreset (int index)
{
    const auto& list = factoryPresets();
    if (index < 0 || index >= (int) list.size()) return;
    for (const auto& [id, value] : list[(size_t) index].values)
        if (auto* p = state.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void SpectralDuckerProcessor::getStateInformation (MemoryBlock& destData)
{
    auto s = state.copyState();
    s.setProperty ("formatVersion", 1, nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, destData);
}

void SpectralDuckerProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (state.state.getType()))
            state.replaceState (ValueTree::fromXml (*xml));
}

AudioProcessorEditor* SpectralDuckerProcessor::createEditor() { return new SpectralDuckerEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new SpectralDuckerProcessor(); }
