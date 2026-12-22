#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;

AudioProcessorValueTreeState::ParameterLayout MidSideProcessor::createLayout()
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
    l.add (num ("mid", "Mid Gain", -24.0f, 12.0f, 0.0f, "dB", 2));
    l.add (num ("side", "Side Gain", -24.0f, 12.0f, 0.0f, "dB", 2));
    l.add (num ("width", "Width", 0.0f, 200.0f, 100.0f, "%", 0));
    l.add (num ("balance", "Balance", -100.0f, 100.0f, 0.0f, "", 0));
    l.add (flag ("monobass", "Mono Bass"));
    l.add (num ("monohz", "Mono Bass Freq", 20.0f, 500.0f, 120.0f, "Hz", 0, 120.0f));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "listen", 1 }, "Listen", StringArray { "Stereo", "Mid", "Side" }, 0));
    l.add (flag ("swap", "Swap L/R"));
    l.add (flag ("invl", "Invert L"));
    l.add (flag ("invr", "Invert R"));
    l.add (flag ("inms", "Input M/S"));
    l.add (flag ("outms", "Output M/S"));
    l.add (num ("output", "Output", -24.0f, 12.0f, 0.0f, "dB", 2));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "bypass", 1 }, "Bypass", false));
    return l;
}

MidSideProcessor::MidSideProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "XazaMidSide", createLayout())
{
    bypassParam = dynamic_cast<AudioParameterBool*> (state.getParameter ("bypass"));
}

bool MidSideProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo()) return false;
    return layouts.getMainInputChannelSet() == out;
}

xaza::ms::Params MidSideProcessor::readParams() const
{
    auto v = [this] (const char* id) { return state.getRawParameterValue (id)->load(); };
    xaza::ms::Params p;
    p.midDb = v ("mid");
    p.sideDb = v ("side");
    p.width = v ("width") * 0.01;
    p.balance = v ("balance") * 0.01;
    p.monoBass = v ("monobass") > 0.5f;
    p.monoHz = v ("monohz");
    p.listen = (xaza::ms::Listen) jlimit (0, 2, (int) v ("listen"));
    p.swap = v ("swap") > 0.5f;
    p.invertL = v ("invl") > 0.5f;
    p.invertR = v ("invr") > 0.5f;
    p.inputMs = v ("inms") > 0.5f;
    p.outputMs = v ("outms") > 0.5f;
    p.outputDb = v ("output");
    return p;
}

void MidSideProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, jmax (16, samplesPerBlock), jmax (1, getTotalNumOutputChannels()));
    engine.snapParams (readParams());
    setLatencySamples (0);
    bypassMix.prepare (sampleRate, 0.02, bypassParam->get() ? 1.0 : 0.0);
    for (auto& d : dryScratch) d.assign ((size_t) jmax (16, samplesPerBlock), 0.0f);
}

void MidSideProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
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

const std::vector<MidSideProcessor::FactoryPreset>& MidSideProcessor::factoryPresets()
{
    static const std::vector<FactoryPreset> presets {
        { "Init",                   { { "mid", 0.0f }, { "side", 0.0f }, { "width", 100.0f }, { "balance", 0.0f }, { "monobass", 0.0f }, { "monohz", 120.0f }, { "output", 0.0f } } },
        { "Master: Mono Bass 100",  { { "mid", 0.0f }, { "side", 0.0f }, { "width", 100.0f }, { "balance", 0.0f }, { "monobass", 1.0f }, { "monohz", 100.0f }, { "output", 0.0f } } },
        { "Master: Subtle Wide",    { { "mid", 0.0f }, { "side", 1.0f }, { "width", 110.0f }, { "balance", 0.0f }, { "monobass", 1.0f }, { "monohz", 120.0f }, { "output", -0.3f } } },
        { "Club Safe (Mono 150)",   { { "mid", 0.0f }, { "side", 0.0f }, { "width", 100.0f }, { "balance", 0.0f }, { "monobass", 1.0f }, { "monohz", 150.0f }, { "output", 0.0f } } },
        { "Focus Centre",           { { "mid", 1.0f }, { "side", -2.0f }, { "width", 90.0f }, { "balance", 0.0f }, { "monobass", 0.0f }, { "monohz", 120.0f }, { "output", -0.5f } } },
        { "Wide Pads",              { { "mid", -1.0f }, { "side", 2.0f }, { "width", 140.0f }, { "balance", 0.0f }, { "monobass", 1.0f }, { "monohz", 200.0f }, { "output", -0.5f } } },
        { "Mono Check",             { { "mid", 0.0f }, { "side", 0.0f }, { "width", 0.0f }, { "balance", 0.0f }, { "monobass", 0.0f }, { "monohz", 120.0f }, { "output", 0.0f } } },
        { "Narrow Overheads",       { { "mid", 0.0f }, { "side", -3.0f }, { "width", 75.0f }, { "balance", 0.0f }, { "monobass", 1.0f }, { "monohz", 80.0f }, { "output", 0.0f } } },
    };
    return presets;
}

void MidSideProcessor::applyFactoryPreset (int index)
{
    const auto& list = factoryPresets();
    if (index < 0 || index >= (int) list.size()) return;
    for (const auto& [id, value] : list[(size_t) index].values)
        if (auto* p = state.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
    for (auto* id : { "listen", "swap", "invl", "invr", "inms", "outms" })
        if (auto* p = state.getParameter (id)) p->setValueNotifyingHost (0.0f);
}

void MidSideProcessor::getStateInformation (MemoryBlock& destData)
{
    auto s = state.copyState();
    s.setProperty ("formatVersion", 1, nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, destData);
}

void MidSideProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (state.state.getType()))
            state.replaceState (ValueTree::fromXml (*xml));
}

AudioProcessorEditor* MidSideProcessor::createEditor() { return new MidSideEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new MidSideProcessor(); }
