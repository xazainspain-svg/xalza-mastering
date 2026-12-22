#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;
namespace cr = xaza::vdr;

AudioProcessorValueTreeState::ParameterLayout VintageVerbProcessor::createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout l;
    auto num = [] (const String& id, const String& name, NormalisableRange<float> r, float def, const String& unit, int decimals)
    {
        return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def,
                   AudioParameterFloatAttributes().withLabel (unit)
                       .withStringFromValueFunction ([unit, decimals] (float v, int) { return String (v, decimals) + (unit.isEmpty() ? "" : " " + unit); }));
    };
    auto skewed = [] (float a, float b, float step, float centre) { NormalisableRange<float> r (a, b, step); r.setSkewForCentre (centre); return r; };
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "program", 1 }, "Program", StringArray { "Large Hall", "Medium Hall", "Plate", "Room", "Chamber" }, 0));
    l.add (num ("mix", "Mix", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 25.0f, "%", 0));
    l.add (num ("predelay", "Predelay", skewed (0.0f, 300.0f, 0.1f, 40.0f), 0.0f, "ms", 1));
    l.add (num ("midDecay", "Mid Decay", skewed (0.3f, 20.0f, 0.01f, 2.5f), 2.0f, "s", 2));
    l.add (num ("bassDecay", "Bass Decay", skewed (0.3f, 20.0f, 0.01f, 2.5f), 2.4f, "s", 2));
    l.add (num ("crossover", "Crossover", skewed (100.0f, 1500.0f, 1.0f, 400.0f), 500.0f, "Hz", 0));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "trebleCut", 1 }, "Treble Cut", skewed (1500.0f, 20000.0f, 1.0f, 6000.0f), 7000.0f,
               AudioParameterFloatAttributes().withLabel ("Hz").withStringFromValueFunction ([] (float v, int) { return v >= 19900.0f ? String ("Off") : String (v / 1000.0f, 1) + " kHz"; })));
    l.add (num ("diffusion", "Diffusion", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 70.0f, "%", 0));
    l.add (num ("depth", "Depth", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 40.0f, "%", 0));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "bandwidth", 1 }, "Bandwidth", skewed (6000.0f, 20000.0f, 1.0f, 11000.0f), 12000.0f,
               AudioParameterFloatAttributes().withLabel ("Hz").withStringFromValueFunction ([] (float v, int) { return v >= 19900.0f ? String ("Full") : String (v / 1000.0f, 1) + " kHz"; })));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "bits", 1 }, "Bits", StringArray { "Off", "16 bit", "12 bit" }, 0));
    l.add (num ("width", "Width", NormalisableRange<float> (0.0f, 150.0f, 0.1f), 100.0f, "%", 0));
    l.add (num ("output", "Output", NormalisableRange<float> (-18.0f, 12.0f, 0.01f), 0.0f, "dB", 1));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "bypass", 1 }, "Bypass", false));
    return l;
}

VintageVerbProcessor::VintageVerbProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "XazaVintageVerb", createLayout())
{
    bypassParam = dynamic_cast<AudioParameterBool*> (state.getParameter ("bypass"));
    engine.prepare (48000.0);
}

bool VintageVerbProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo()) return false;
    const auto in = layouts.getMainInputChannelSet();
    return in == out || (in == AudioChannelSet::mono() && out == AudioChannelSet::stereo());
}

cr::Settings VintageVerbProcessor::settings() const
{
    auto v = [this] (const char* id) { return state.getRawParameterValue (id)->load(); };
    cr::Settings s;
    s.program = (cr::Program) jlimit (0, 4, (int) v ("program"));
    s.mix = v ("mix") * 0.01f; s.predelayMs = v ("predelay"); s.midDecay = v ("midDecay"); s.bassDecay = v ("bassDecay");
    s.crossover = v ("crossover"); s.trebleCut = v ("trebleCut"); s.diffusion = v ("diffusion") * 0.01f; s.depth = v ("depth") * 0.01f;
    s.bandwidth = v ("bandwidth"); s.bits = (cr::Bits) jlimit (0, 2, (int) v ("bits")); s.width = v ("width") * 0.01f;
    return s;
}

void VintageVerbProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    preparedRate = sampleRate;
    engine.prepare (sampleRate);
    setLatencySamples (0);
    bypassMix.prepare (sampleRate, 0.02, bypassParam->get() ? 1.0 : 0.0);
    outGain.prepare (sampleRate, 0.02, xaza::dsp::dbToGain (state.getRawParameterValue ("output")->load()));
    for (auto& d : dryScratch) d.assign ((size_t) jmax (16, samplesPerBlock), 0.0f);
}

void VintageVerbProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    const xazaui::VisualTap::Block visualBlock (visualTap, buffer);
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int inCh = getTotalNumInputChannels(), outCh = jmin (2, getTotalNumOutputChannels(), buffer.getNumChannels());
    if (n == 0 || outCh == 0) return;
    if (inCh == 1 && outCh == 2) buffer.copyFrom (1, 0, buffer, 0, 0, n);

    bypassMix.setTarget (bypassParam->get() ? 1.0 : 0.0);
    const bool bypassActive = bypassMix.isSmoothing() || bypassMix.getCurrent() > 0.0;
    if (bypassActive)
    {
        if ((int) dryScratch[0].size() < n) for (auto& d : dryScratch) d.resize ((size_t) n);
        for (int c = 0; c < outCh; ++c) std::copy (buffer.getReadPointer (c), buffer.getReadPointer (c) + n, dryScratch[(size_t) c].begin());
    }
    float* io[2] = { buffer.getWritePointer (0), outCh > 1 ? buffer.getWritePointer (1) : nullptr };
    engine.process (io, outCh, n, settings());
    float pk = 0.0f;
    for (int c = 0; c < outCh; ++c) pk = jmax (pk, buffer.getMagnitude (c, 0, n));
    wetLevel = jmax (Decibels::gainToDecibels (pk, -120.0f), wetLevel.load() - 1.0f);

    outGain.setTarget (xaza::dsp::dbToGain (state.getRawParameterValue ("output")->load()));
    for (int i = 0; i < n; ++i)
    {
        const float g = (float) outGain.next();
        for (int c = 0; c < outCh; ++c) io[c][i] *= g;
    }
    if (bypassActive)
        for (int i = 0; i < n; ++i)
        {
            const float b = (float) bypassMix.next();
            for (int c = 0; c < outCh; ++c) io[c][i] += b * (dryScratch[(size_t) c][(size_t) i] - io[c][i]);
        }
    for (int c = outCh; c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, n);
}

const std::vector<VintageVerbProcessor::FactoryPreset>& VintageVerbProcessor::factoryPresets()
{
    // program, mix %, predelay, mid s, bass s, crossover, treble cut, diffusion %, depth %, bandwidth, bits, width %
    struct P { const char* name; float pr, mix, pre, md, bd, xo, tc, df, dp, bw, bt, wid; };
    static const P list[] = {
        { "Init",            0, 25,  0, 2.0f, 2.4f, 500,  7000, 70, 40, 12000, 0, 100 },
        { "Big Hall",     0, 30, 30, 3.5f, 4.5f, 450,  6000, 80, 45, 11000, 0, 120 },
        { "Vocal Medium Hall",1, 22, 20, 1.8f, 2.0f, 500,  7500, 70, 35, 12000, 0, 110 },
        { "Bright Plate",    2, 25,  5, 1.6f, 1.4f, 600, 11000, 85, 25, 15000, 0, 100 },
        { "Drum Room",       3, 18,  0, 0.7f, 0.8f, 400,  6000, 60, 15, 10000, 0, 100 },
        { "Warm Chamber",    4, 25, 10, 1.4f, 1.9f, 350,  5000, 70, 30,  9000, 0, 100 },
        { "Lo-Fi Hall",      0, 30, 20, 3.0f, 3.5f, 500,  4500, 75, 55,  7000, 2, 120 },
        { "Endless Pad",     0, 40, 60, 12.0f, 14.0f, 400, 5000, 90, 60, 10000, 1, 140 },
    };
    static const std::vector<FactoryPreset> presets = []
    {
        std::vector<FactoryPreset> v;
        for (const auto& p : list)
            v.push_back ({ p.name, { { "program", p.pr }, { "mix", p.mix }, { "predelay", p.pre }, { "midDecay", p.md }, { "bassDecay", p.bd }, { "crossover", p.xo },
                                     { "trebleCut", p.tc }, { "diffusion", p.df }, { "depth", p.dp }, { "bandwidth", p.bw }, { "bits", p.bt }, { "width", p.wid } } });
        return v;
    }();
    return presets;
}

void VintageVerbProcessor::applyFactoryPreset (int index)
{
    const auto& list = factoryPresets();
    if (index < 0 || index >= (int) list.size()) return;
    for (const auto& [id, value] : list[(size_t) index].values)
        if (auto* p = state.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void VintageVerbProcessor::getStateInformation (MemoryBlock& destData)
{
    auto s = state.copyState();
    s.setProperty ("formatVersion", 1, nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, destData);
}

void VintageVerbProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (state.state.getType()))
            state.replaceState (ValueTree::fromXml (*xml));
}

AudioProcessorEditor* VintageVerbProcessor::createEditor() { return new VintageVerbEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new VintageVerbProcessor(); }
