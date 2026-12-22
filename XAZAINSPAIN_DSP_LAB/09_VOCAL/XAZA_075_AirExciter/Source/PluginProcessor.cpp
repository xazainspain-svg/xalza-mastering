#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;
using namespace xaza::axc;

AudioProcessorValueTreeState::ParameterLayout AirExciterProcessor::createLayout()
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
    l.add (num ("midair", "Mid Air", 0.0f, 12.0f, 3.0f, "dB", 1));
    l.add (num ("midfreq", "Mid Air Freq", 2000.0f, 8000.0f, 5000.0f, "Hz", 0, 4000.0f));
    l.add (num ("highair", "High Air", 0.0f, 12.0f, 4.0f, "dB", 1));
    l.add (num ("highfreq", "High Air Freq", 6000.0f, 20000.0f, 10000.0f, "Hz", 0, 11000.0f));
    l.add (num ("sensitivity", "Sensitivity", -60.0f, 0.0f, -30.0f, "dBFS", 1));
    l.add (num ("smooth", "Smooth", 0.0f, 100.0f, 50.0f, "%", 0));
    l.add (num ("harmonics", "Harmonics", 0.0f, 100.0f, 0.0f, "%", 0));
    l.add (num ("mix", "Mix", 0.0f, 100.0f, 100.0f, "%", 0));
    l.add (num ("output", "Output", -12.0f, 12.0f, 0.0f, "dB", 1));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "bypass", 1 }, "Bypass", false));
    return l;
}

AirExciterProcessor::AirExciterProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "XazaAirExciter", createLayout())
{
    bypassParam = dynamic_cast<AudioParameterBool*> (state.getParameter ("bypass"));
    setLatencySamples (0);
}

bool AirExciterProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo()) return false;
    return layouts.getMainInputChannelSet() == out;
}

Params AirExciterProcessor::readParams() const
{
    auto v = [this] (const String& id) { return state.getRawParameterValue (id)->load(); };
    Params p;
    p.midAirDb = v ("midair");
    p.midAirHz = v ("midfreq");
    p.highAirDb = v ("highair");
    p.highAirHz = v ("highfreq");
    p.sensitivityDb = v ("sensitivity");
    p.smooth = v ("smooth") * 0.01;
    p.harmonics = v ("harmonics") * 0.01;
    p.mix = v ("mix") * 0.01;
    p.outputDb = v ("output");
    return p;
}

void AirExciterProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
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

void AirExciterProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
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

const std::vector<AirExciterProcessor::FactoryPreset>& AirExciterProcessor::factoryPresets()
{
    // mid air dB, mid Hz, high air dB, high Hz, sensitivity dBFS, smooth %, harmonics %, mix %
    auto pr = [] (const char* name, float ma, float mf, float ha, float hf, float se, float sm, float hm, float mx)
    { return FactoryPreset { name, { { "midair", ma }, { "midfreq", mf }, { "highair", ha }, { "highfreq", hf }, { "sensitivity", se }, { "smooth", sm },
                                     { "harmonics", hm }, { "mix", mx }, { "output", 0.0f } } }; };
    static const std::vector<FactoryPreset> presets {
        pr ("Init",               3, 5000, 4,  10000, -30, 50, 0,  100),
        pr ("Vocal Sheen",        2, 5000, 5,  12000, -32, 60, 15, 100),
        pr ("Gentle Master Air",  0, 5000, 2,  16000, -24, 40, 0,  100),
        pr ("Bright Acoustic",    4, 4000, 3,  10000, -30, 30, 10, 100),
        pr ("Dull Mix Rescue",    5, 6000, 6,  9000,  -36, 70, 25, 100),
        pr ("Silky Top (No Bite)",0, 5000, 6,  14000, -40, 90, 0,  100),
        pr ("Presence Lift",      6, 3000, 0,  10000, -30, 50, 0,  100),
        pr ("Harmonic Sparkle",   0, 5000, 2,  12000, -30, 50, 60, 100),
        pr ("Parallel Shine",     8, 6000, 10, 11000, -36, 70, 30, 40),
    };
    return presets;
}

void AirExciterProcessor::applyFactoryPreset (int index)
{
    const auto& list = factoryPresets();
    if (index < 0 || index >= (int) list.size()) return;
    for (const auto& [id, value] : list[(size_t) index].values)
        if (auto* p = state.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void AirExciterProcessor::getStateInformation (MemoryBlock& destData)
{
    auto s = state.copyState();
    s.setProperty ("formatVersion", 1, nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, destData);
}

void AirExciterProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (state.state.getType()))
            state.replaceState (ValueTree::fromXml (*xml));
}

AudioProcessorEditor* AirExciterProcessor::createEditor() { return new AirExciterEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new AirExciterProcessor(); }
