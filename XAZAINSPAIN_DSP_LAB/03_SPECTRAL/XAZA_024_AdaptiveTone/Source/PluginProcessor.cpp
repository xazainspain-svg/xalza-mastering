#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;
using namespace xaza::atone;

AudioProcessorValueTreeState::ParameterLayout AdaptiveToneProcessor::createLayout()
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
    l.add (num ("amount", "Amount", 0.0f, 100.0f, 100.0f, "%", 0));
    l.add (num ("body", "Body", -6.0f, 9.0f, 3.0f, "dB", 1));
    l.add (num ("bodyfreq", "Body Freq", 40.0f, 400.0f, 120.0f, "Hz", 0, 120.0f));
    l.add (num ("presence", "Presence", -6.0f, 6.0f, 0.0f, "dB", 1));
    l.add (num ("presfreq", "Presence Freq", 800.0f, 6000.0f, 2500.0f, "Hz", 0, 2500.0f));
    l.add (num ("air", "Air", -6.0f, 9.0f, 3.0f, "dB", 1));
    l.add (num ("airfreq", "Air Freq", 3000.0f, 16000.0f, 10000.0f, "Hz", 0, 8000.0f));
    l.add (num ("adapt", "Adapt", 0.0f, 100.0f, 50.0f, "%", 0));
    l.add (num ("reference", "Reference", -40.0f, 0.0f, -18.0f, "dBFS", 1));
    l.add (num ("speed", "Speed", 50.0f, 3000.0f, 400.0f, "ms", 0, 400.0f));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "levelcomp", 1 }, "Level Comp", true));
    l.add (num ("mix", "Mix", 0.0f, 100.0f, 100.0f, "%", 0));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "delta", 1 }, "Delta", false));
    l.add (num ("output", "Output", -24.0f, 12.0f, 0.0f, "dB", 1));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "bypass", 1 }, "Bypass", false));
    return l;
}

AdaptiveToneProcessor::AdaptiveToneProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "XazaAdaptiveTone", createLayout())
{
    bypassParam = dynamic_cast<AudioParameterBool*> (state.getParameter ("bypass"));
    setLatencySamples (0);
}

bool AdaptiveToneProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo()) return false;
    return layouts.getMainInputChannelSet() == out;
}

Params AdaptiveToneProcessor::readParams() const
{
    auto v = [this] (const String& id) { return state.getRawParameterValue (id)->load(); };
    Params p;
    p.amount = v ("amount") * 0.01;
    p.bodyDb = v ("body");
    p.bodyHz = v ("bodyfreq");
    p.presenceDb = v ("presence");
    p.presenceHz = v ("presfreq");
    p.airDb = v ("air");
    p.airHz = v ("airfreq");
    p.adapt = v ("adapt") * 0.01;
    p.referenceDb = v ("reference");
    p.speedMs = v ("speed");
    p.levelComp = v ("levelcomp") > 0.5f;
    p.mix = v ("mix") * 0.01;
    p.delta = v ("delta") > 0.5f;
    p.outputDb = v ("output");
    return p;
}

void AdaptiveToneProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    const int chans = jmax (1, getTotalNumOutputChannels());
    engine.prepare (sampleRate, chans);
    engine.snapParams (readParams());
    setLatencySamples (0);
    bypassDelay.prepare (chans, 1);
    bypassDelay.setDelay (0);
    bypassMix.prepare (sampleRate, 0.02, bypassParam->get() ? 1.0 : 0.0);
    for (auto& d : dryScratch) d.assign ((size_t) jmax (16, samplesPerBlock), 0.0f);
}

void AdaptiveToneProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    const xazaui::VisualTap::Block visualBlock (visualTap, buffer);
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples(), chans = jmin (2, buffer.getNumChannels());
    for (int c = getTotalNumInputChannels(); c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, n);
    if (n == 0) return;

    bypassMix.setTarget (bypassParam->get() ? 1.0 : 0.0);
    const bool bypassActive = bypassMix.isSmoothing() || bypassMix.getCurrent() > 0.0;

    engine.setParams (readParams());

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

const std::vector<AdaptiveToneProcessor::FactoryPreset>& AdaptiveToneProcessor::factoryPresets()
{
    // amount %, body dB, body Hz, presence dB, presence Hz, air dB, air Hz, adapt %, reference dBFS, speed ms
    auto pr = [] (const char* name, float am, float bo, float bf, float pe, float pf, float ai, float af, float ad, float re, float sp)
    { return FactoryPreset { name, { { "amount", am }, { "body", bo }, { "bodyfreq", bf }, { "presence", pe }, { "presfreq", pf }, { "air", ai }, { "airfreq", af },
                                     { "adapt", ad }, { "reference", re }, { "speed", sp }, { "levelcomp", 1.0f }, { "mix", 100.0f }, { "delta", 0.0f }, { "output", 0.0f } } }; };
    static const std::vector<FactoryPreset> presets {
        pr ("Init",                    100, 3,  120, 0,  2500, 3,  10000, 50,  -18, 400),
        pr ("Quiet Passages Fuller",   100, 4,  100, 0,  2500, 4,  10000, 100, -16, 800),
        pr ("Static Warm",             100, 3,  150, -1, 2500, 0,  10000, 0,   -18, 400),
        pr ("Static Open",             100, 0,  120, 1,  3000, 4,  12000, 0,   -18, 400),
        pr ("Low Volume Listening",    100, 6,  90,  0,  2500, 5,  9000,  100, -20, 1000),
        pr ("Vocal Body + Air",        80,  2,  180, 1,  3500, 3,  11000, 50,  -20, 300),
        pr ("De-Harsh Mids",           100, 0,  120, -3, 2800, 1,  10000, 0,   -18, 400),
        pr ("Master Subtle",           60,  2,  100, 0,  2500, 2,  12000, 50,  -14, 1500),
        pr ("Thin Up (Reduce Body)",   100, -3, 200, 0,  2500, 1,  10000, 0,   -18, 400),
    };
    return presets;
}

void AdaptiveToneProcessor::applyFactoryPreset (int index)
{
    const auto& list = factoryPresets();
    if (index < 0 || index >= (int) list.size()) return;
    for (const auto& [id, value] : list[(size_t) index].values)
        if (auto* p = state.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void AdaptiveToneProcessor::getStateInformation (MemoryBlock& destData)
{
    auto s = state.copyState();
    s.setProperty ("formatVersion", 1, nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, destData);
}

void AdaptiveToneProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (state.state.getType()))
            state.replaceState (ValueTree::fromXml (*xml));
}

AudioProcessorEditor* AdaptiveToneProcessor::createEditor() { return new AdaptiveToneEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new AdaptiveToneProcessor(); }
