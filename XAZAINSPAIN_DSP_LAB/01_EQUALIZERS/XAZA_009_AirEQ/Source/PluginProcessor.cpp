#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;
using xaza::air::Params;

AudioProcessorValueTreeState::ParameterLayout AirEqProcessor::createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout l;
    auto num = [] (const String& id, const String& name, NormalisableRange<float> r, float def, const String& unit, int decimals)
    {
        return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def,
                   AudioParameterFloatAttributes().withLabel (unit)
                       .withStringFromValueFunction ([unit, decimals] (float v, int) { return String (v, decimals) + (unit.isEmpty() ? "" : " " + unit); }));
    };
    const char* names[] = { "Sub 10 Hz", "40 Hz", "160 Hz", "650 Hz", "2.5 kHz" };
    for (int i = 0; i < xaza::air::numBells; ++i)
        l.add (num ("band" + String (i), names[i], NormalisableRange<float> (-10.0f, 10.0f, 0.01f), 0.0f, "dB", 1));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "airFreq", 1 }, "Air Freq", StringArray { "2.5 kHz", "5 kHz", "10 kHz", "15 kHz", "20 kHz", "40 kHz" }, 4));
    l.add (num ("air", "Air Gain", NormalisableRange<float> (0.0f, 15.0f, 0.01f), 0.0f, "dB", 1));
    l.add (num ("output", "Output", NormalisableRange<float> (-12.0f, 12.0f, 0.01f), 0.0f, "dB", 1));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "bypass", 1 }, "Bypass", false));
    return l;
}

AirEqProcessor::AirEqProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "XazaAirEQ", createLayout())
{
    bypassParam = dynamic_cast<AudioParameterBool*> (state.getParameter ("bypass"));
}

bool AirEqProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo()) return false;
    return layouts.getMainInputChannelSet() == out;
}

Params AirEqProcessor::readParams() const
{
    auto v = [this] (const String& id) { return state.getRawParameterValue (id)->load(); };
    Params p;
    for (int i = 0; i < xaza::air::numBells; ++i) p.gainDb[(size_t) i] = v ("band" + String (i));
    p.airFreq = jlimit (0, 5, (int) v ("airFreq"));
    p.airDb = v ("air");
    p.outputDb = v ("output");
    return p;
}

void AirEqProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, jmax (16, samplesPerBlock), jmax (1, getTotalNumOutputChannels()));
    engine.snapParams (readParams());
    setLatencySamples (0);
    bypassMix.prepare (sampleRate, 0.02, bypassParam->get() ? 1.0 : 0.0);
    for (auto& d : dryScratch) d.assign ((size_t) jmax (16, samplesPerBlock), 0.0f);
}

void AirEqProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    const xazaui::VisualTap::Block visualBlock (visualTap, buffer);
    juce::ScopedNoDenormals noDenormals;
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
}

const std::vector<AirEqProcessor::FactoryPreset>& AirEqProcessor::factoryPresets()
{
    // Sub, 40, 160, 650, 2.5k (dB), air freq idx (2.5k/5k/10k/15k/20k/40k), air dB, output
    struct P { const char* name; float b[5]; float af, air, out; };
    static const P list[] = {
        { "Init",                 { 0, 0, 0, 0, 0 },           4, 0, 0 },
        { "Open Top 20 kHz",      { 0, 0, 0, 0, 0 },           4, 3, 0 },
        { "Air 40 kHz Sheen",     { 0, 0, 0, 0, 0 },           5, 6, 0 },
        { "Vocal Air 10 kHz",     { 0, 0, -1, 0, 1 },          2, 2.5f, 0 },
        { "Low Weight",           { 1, 2, 0, -0.5f, 0 },       4, 0, 0 },
        { "Mud Clean 160/650",    { 0, 0, -1.5f, -1, 0 },      4, 1.5f, 0 },
        { "Sub Control",          { -3, 1, 0, 0, 0 },          4, 0, 0 },
        { "Master Polish",        { 0.5f, 1, -0.5f, 0, 0.5f }, 3, 2, -0.5f },
    };
    static const std::vector<FactoryPreset> presets = []
    {
        std::vector<FactoryPreset> v;
        for (const auto& p : list)
        {
            FactoryPreset f { p.name, {} };
            for (int i = 0; i < 5; ++i) f.values.push_back ({ "band" + String (i), p.b[i] });
            f.values.push_back ({ "airFreq", p.af }); f.values.push_back ({ "air", p.air }); f.values.push_back ({ "output", p.out });
            v.push_back (f);
        }
        return v;
    }();
    return presets;
}

void AirEqProcessor::applyFactoryPreset (int index)
{
    const auto& list = factoryPresets();
    if (index < 0 || index >= (int) list.size()) return;
    for (const auto& [id, value] : list[(size_t) index].values)
        if (auto* p = state.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void AirEqProcessor::getStateInformation (MemoryBlock& destData)
{
    auto s = state.copyState();
    s.setProperty ("formatVersion", 1, nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, destData);
}

void AirEqProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (state.state.getType()))
            state.replaceState (ValueTree::fromXml (*xml));
}

AudioProcessorEditor* AirEqProcessor::createEditor() { return new AirEqEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new AirEqProcessor(); }
