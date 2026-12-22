#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;

AudioProcessorValueTreeState::ParameterLayout MultibandImagerProcessor::createLayout()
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
    auto flag = [] (const char* id, const char* name) { return std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, false); };
    l.add (num ("f1", "Crossover 1", 40.0f, 500.0f, 120.0f, "Hz", 0, 140.0f));
    l.add (num ("f2", "Crossover 2", 150.0f, 3000.0f, 800.0f, "Hz", 0, 800.0f));
    l.add (num ("f3", "Crossover 3", 1000.0f, 12000.0f, 5000.0f, "Hz", 0, 4500.0f));
    const char* bn[] = { "Low", "Low Mid", "High Mid", "High" };
    const float wd[] = { 0.0f, 0.0f, 20.0f, 30.0f };
    for (int k = 0; k < 4; ++k)
    {
        const String b (bn[k]), i (k + 1);
        l.add (num (("w" + i).toRawUTF8(), (b + " Width").toRawUTF8(), 0.0f, 200.0f, 100.0f, "%", 0));
        l.add (num (("a" + i).toRawUTF8(), (b + " Widen").toRawUTF8(), 0.0f, 100.0f, wd[k], "%", 0));
    }
    l.add (num ("size", "Diffuse Size", 50.0f, 200.0f, 100.0f, "%", 0));
    l.add (num ("output", "Output", -24.0f, 12.0f, 0.0f, "dB", 1));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "bypass", 1 }, "Bypass", false));
    return l;
}

MultibandImagerProcessor::MultibandImagerProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "XazaMultibandImager", createLayout())
{
    bypassParam = dynamic_cast<AudioParameterBool*> (state.getParameter ("bypass"));
}

bool MultibandImagerProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo()) return false;
    return layouts.getMainInputChannelSet() == out;
}

xaza::mbi::Params MultibandImagerProcessor::readParams() const
{
    auto v = [this] (const char* id) { return state.getRawParameterValue (id)->load(); };
    xaza::mbi::Params p;
    p.crossoverHz = { v ("f1"), v ("f2"), v ("f3") };
    p.width = { v ("w1") * 0.01, v ("w2") * 0.01, v ("w3") * 0.01, v ("w4") * 0.01 };
    p.widen = { v ("a1") * 0.01, v ("a2") * 0.01, v ("a3") * 0.01, v ("a4") * 0.01 };
    p.size = v ("size") * 0.01;
    p.outputDb = v ("output");
    return p;
}

void MultibandImagerProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, jmax (1, getTotalNumOutputChannels()));
    engine.snapParams (readParams());
    setLatencySamples (0);
    bypassMix.prepare (sampleRate, 0.02, bypassParam->get() ? 1.0 : 0.0);
    for (auto& d : dryScratch) d.assign ((size_t) jmax (16, samplesPerBlock), 0.0f);
}

void MultibandImagerProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    const xazaui::VisualTap::Block visualBlock (visualTap, buffer);
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples(), chans = jmin (2, buffer.getNumChannels());
    for (int c = getTotalNumInputChannels(); c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, n);
    if (n == 0 || chans == 0) return;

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

const std::vector<MultibandImagerProcessor::FactoryPreset>& MultibandImagerProcessor::factoryPresets()
{
    // f1, f2, f3 Hz; width % low .. high; widen % low .. high
    auto pr = [] (const char* name, float f1, float f2, float f3, std::array<float, 4> w, std::array<float, 4> a)
    { return FactoryPreset { name, { { "f1", f1 }, { "f2", f2 }, { "f3", f3 }, { "w1", w[0] }, { "w2", w[1] }, { "w3", w[2] }, { "w4", w[3] },
                                     { "a1", a[0] }, { "a2", a[1] }, { "a3", a[2] }, { "a4", a[3] }, { "size", 100.0f }, { "output", 0.0f } } }; };
    static const std::vector<FactoryPreset> presets {
        pr ("Init",                       120, 800, 5000, { 100, 100, 100, 100 }, { 0, 0, 20, 30 }),
        pr ("Neutral",                    120, 800, 5000, { 100, 100, 100, 100 }, { 0, 0, 0, 0 }),
        pr ("Master: Mono Low, Open Top", 120, 800, 6000, { 0, 100, 105, 115 },   { 0, 0, 10, 20 }),
        pr ("Wide Air",                   150, 1000, 8000, { 90, 100, 110, 130 }, { 0, 0, 15, 40 }),
        pr ("Focused Centre",             150, 1000, 5000, { 50, 80, 90, 100 },   { 0, 0, 0, 0 }),
        pr ("Synth Bus Spread",           200, 900, 4000, { 50, 110, 130, 140 },  { 0, 20, 40, 40 }),
        pr ("Drum Bus Tight Low",         100, 600, 5000, { 0, 90, 110, 120 },    { 0, 0, 10, 15 }),
        pr ("Mono Below 200, Wide Above", 200, 1000, 5000, { 0, 120, 120, 120 },  { 0, 10, 20, 25 }),
        pr ("Mono Check",                 120, 800, 5000, { 0, 0, 0, 0 },         { 0, 0, 0, 0 }),
    };
    return presets;
}

void MultibandImagerProcessor::applyFactoryPreset (int index)
{
    const auto& list = factoryPresets();
    if (index < 0 || index >= (int) list.size()) return;
    for (const auto& [id, value] : list[(size_t) index].values)
        if (auto* p = state.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void MultibandImagerProcessor::getStateInformation (MemoryBlock& destData)
{
    auto s = state.copyState();
    s.setProperty ("formatVersion", 1, nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, destData);
}

void MultibandImagerProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (state.state.getType()))
            state.replaceState (ValueTree::fromXml (*xml));
}

AudioProcessorEditor* MultibandImagerProcessor::createEditor() { return new MultibandImagerEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new MultibandImagerProcessor(); }
