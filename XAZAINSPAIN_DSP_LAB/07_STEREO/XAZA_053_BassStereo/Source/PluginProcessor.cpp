#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;

AudioProcessorValueTreeState::ParameterLayout BassStereoProcessor::createLayout()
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
    l.add (num ("f1", "Crossover 1", 20.0f, 250.0f, 60.0f, "Hz", 0, 70.0f));
    l.add (num ("f2", "Crossover 2", 40.0f, 600.0f, 150.0f, "Hz", 0, 160.0f));
    l.add (num ("f3", "Crossover 3", 80.0f, 2000.0f, 400.0f, "Hz", 0, 400.0f));
    l.add (num ("w1", "Width Band 1", 0.0f, 200.0f, 0.0f, "%", 0));
    l.add (num ("w2", "Width Band 2", 0.0f, 200.0f, 50.0f, "%", 0));
    l.add (num ("w3", "Width Band 3", 0.0f, 200.0f, 100.0f, "%", 0));
    l.add (num ("w4", "Width Above", 0.0f, 200.0f, 100.0f, "%", 0));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "listen", 1 }, "Listen", StringArray { "Stereo", "Side" }, 0));
    l.add (num ("output", "Output", -24.0f, 12.0f, 0.0f, "dB", 1));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "bypass", 1 }, "Bypass", false));
    return l;
}

BassStereoProcessor::BassStereoProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "XazaBassStereo", createLayout())
{
    bypassParam = dynamic_cast<AudioParameterBool*> (state.getParameter ("bypass"));
}

bool BassStereoProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo()) return false;
    return layouts.getMainInputChannelSet() == out;
}

xaza::bst::Params BassStereoProcessor::readParams() const
{
    auto v = [this] (const char* id) { return state.getRawParameterValue (id)->load(); };
    xaza::bst::Params p;
    p.crossoverHz = { v ("f1"), v ("f2"), v ("f3") };
    p.width = { v ("w1") * 0.01, v ("w2") * 0.01, v ("w3") * 0.01, v ("w4") * 0.01 };
    p.listen = (xaza::bst::Listen) jlimit (0, 1, (int) v ("listen"));
    p.outputDb = v ("output");
    return p;
}

void BassStereoProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, jmax (1, getTotalNumOutputChannels()));
    engine.snapParams (readParams());
    setLatencySamples (0);
    bypassMix.prepare (sampleRate, 0.02, bypassParam->get() ? 1.0 : 0.0);
    for (auto& d : dryScratch) d.assign ((size_t) jmax (16, samplesPerBlock), 0.0f);
}

void BassStereoProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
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

const std::vector<BassStereoProcessor::FactoryPreset>& BassStereoProcessor::factoryPresets()
{
    // f1, f2, f3 Hz; width % band 1 .. 3 and above
    auto pr = [] (const char* name, float f1, float f2, float f3, float w1, float w2, float w3, float w4)
    { return FactoryPreset { name, { { "f1", f1 }, { "f2", f2 }, { "f3", f3 }, { "w1", w1 }, { "w2", w2 }, { "w3", w3 }, { "w4", w4 }, { "listen", 0.0f }, { "output", 0.0f } } }; };
    static const std::vector<FactoryPreset> presets {
        pr ("Init",                         60,  150, 400,  0,   50,  100, 100),
        pr ("Neutral (all 100 %)",          60,  150, 400,  100, 100, 100, 100),
        pr ("Club Safe: Mono below 120",    120, 250, 600,  0,   100, 100, 100),
        pr ("Gradual Mono Low End",         50,  100, 200,  0,   30,  70,  100),
        pr ("Tight Sub, Wide Top",          70,  200, 1000, 0,   80,  100, 120),
        pr ("Vinyl Cut Safe",               150, 300, 800,  0,   40,  90,  100),
        pr ("Wider Low Mids",               60,  150, 500,  0,   100, 130, 100),
        pr ("Narrow Mud Region",            60,  200, 500,  0,   100, 60,  100),
        pr ("Mono Check (all 0 %)",         60,  150, 400,  0,   0,   0,   0),
    };
    return presets;
}

void BassStereoProcessor::applyFactoryPreset (int index)
{
    const auto& list = factoryPresets();
    if (index < 0 || index >= (int) list.size()) return;
    for (const auto& [id, value] : list[(size_t) index].values)
        if (auto* p = state.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
    for (auto* id : { "listen", "swap", "invl", "invr", "inms", "outms" })
        if (auto* p = state.getParameter (id)) p->setValueNotifyingHost (0.0f);
}

void BassStereoProcessor::getStateInformation (MemoryBlock& destData)
{
    auto s = state.copyState();
    s.setProperty ("formatVersion", 1, nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, destData);
}

void BassStereoProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (state.state.getType()))
            state.replaceState (ValueTree::fromXml (*xml));
}

AudioProcessorEditor* BassStereoProcessor::createEditor() { return new BassStereoEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new BassStereoProcessor(); }
