#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;
namespace cr = xaza::plt;

AudioProcessorValueTreeState::ParameterLayout PlateReverbProcessor::createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout l;
    auto num = [] (const String& id, const String& name, NormalisableRange<float> r, float def, const String& unit, int decimals)
    {
        return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def,
                   AudioParameterFloatAttributes().withLabel (unit)
                       .withStringFromValueFunction ([unit, decimals] (float v, int) { return String (v, decimals) + (unit.isEmpty() ? "" : " " + unit); }));
    };
    auto skewed = [] (float a, float b, float step, float centre) { NormalisableRange<float> r (a, b, step); r.setSkewForCentre (centre); return r; };
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "plate", 1 }, "Plate", StringArray { "Large", "Small" }, 0));
    l.add (num ("mix", "Mix", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 25.0f, "%", 0));
    l.add (num ("predelay", "Predelay", skewed (0.0f, 250.0f, 0.1f, 40.0f), 0.0f, "ms", 1));
    l.add (num ("decay", "Decay", skewed (0.3f, 8.0f, 0.01f, 2.0f), 2.0f, "s", 2));
    l.add (num ("bass", "Bass Decay", skewed (0.3f, 1.5f, 0.01f, 0.8f), 0.8f, "x", 2));
    l.add (num ("damping", "Damping", skewed (0.1f, 1.0f, 0.01f, 0.5f), 0.5f, "x", 2));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "dampFreq", 1 }, "Damp Freq", skewed (1000.0f, 12000.0f, 1.0f, 4000.0f), 4000.0f,
               AudioParameterFloatAttributes().withLabel ("Hz").withStringFromValueFunction ([] (float v, int) { return String (v / 1000.0f, 1) + " kHz"; })));
    l.add (num ("lowCut", "Low Cut", skewed (20.0f, 600.0f, 1.0f, 120.0f), 80.0f, "Hz", 0));
    l.add (num ("density", "Density", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 80.0f, "%", 0));
    l.add (num ("modulation", "Modulation", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 30.0f, "%", 0));
    l.add (num ("width", "Width", NormalisableRange<float> (0.0f, 150.0f, 0.1f), 100.0f, "%", 0));
    l.add (num ("output", "Output", NormalisableRange<float> (-18.0f, 12.0f, 0.01f), 0.0f, "dB", 1));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "bypass", 1 }, "Bypass", false));
    return l;
}

PlateReverbProcessor::PlateReverbProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "XazaPlateReverb", createLayout())
{
    bypassParam = dynamic_cast<AudioParameterBool*> (state.getParameter ("bypass"));
    engine.prepare (48000.0);
}

bool PlateReverbProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo()) return false;
    const auto in = layouts.getMainInputChannelSet();
    return in == out || (in == AudioChannelSet::mono() && out == AudioChannelSet::stereo());
}

cr::Settings PlateReverbProcessor::settings() const
{
    auto v = [this] (const char* id) { return state.getRawParameterValue (id)->load(); };
    cr::Settings s;
    s.plate = (cr::Plate) jlimit (0, 1, (int) v ("plate"));
    s.mix = v ("mix") * 0.01f; s.predelayMs = v ("predelay"); s.decaySec = v ("decay");
    s.bassMult = v ("bass"); s.damping = v ("damping"); s.dampFreq = v ("dampFreq"); s.lowCut = v ("lowCut");
    s.density = v ("density") * 0.01f; s.modulation = v ("modulation") * 0.01f; s.width = v ("width") * 0.01f;
    return s;
}

void PlateReverbProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    preparedRate = sampleRate;
    engine.prepare (sampleRate);
    setLatencySamples (0);
    bypassMix.prepare (sampleRate, 0.02, bypassParam->get() ? 1.0 : 0.0);
    outGain.prepare (sampleRate, 0.02, xaza::dsp::dbToGain (state.getRawParameterValue ("output")->load()));
    for (auto& d : dryScratch) d.assign ((size_t) jmax (16, samplesPerBlock), 0.0f);
}

void PlateReverbProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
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

const std::vector<PlateReverbProcessor::FactoryPreset>& PlateReverbProcessor::factoryPresets()
{
    // plate, mix %, predelay, decay, bass x, damping x, damp Hz, low cut, density %, modulation %, width %
    struct P { const char* name; float pl, mix, pre, dec, bs, dm, df, lc, den, mod, wid; };
    static const P list[] = {
        { "Init",           0, 25,  0, 2.0f, 0.8f, 0.5f, 4000,  80, 80, 30, 100 },
        { "Vocal Plate",    0, 22, 25, 1.8f, 0.7f, 0.5f, 5000, 150, 85, 35, 110 },
        { "Snare Plate",    1, 25,  5, 1.2f, 0.6f, 0.6f, 6000, 200, 90, 15, 100 },
        { "Bright Long",    0, 30, 15, 4.5f, 0.8f, 0.8f, 8000, 100, 85, 30, 120 },
        { "Dark Plate",     0, 25, 10, 2.5f, 1.0f, 0.25f, 2500, 60, 80, 25, 100 },
        { "Short Small",    1, 20,  0, 0.6f, 0.7f, 0.6f, 5000, 120, 75, 10, 100 },
        { "Drum Room Plate",1, 18,  0, 0.9f, 0.9f, 0.5f, 4500,  60, 70, 10,  90 },
        { "Ambient Wash",   0, 40, 40, 7.0f, 1.2f, 0.4f, 3500,  80, 90, 50, 140 },
    };
    static const std::vector<FactoryPreset> presets = []
    {
        std::vector<FactoryPreset> v;
        for (const auto& p : list)
            v.push_back ({ p.name, { { "plate", p.pl }, { "mix", p.mix }, { "predelay", p.pre }, { "decay", p.dec }, { "bass", p.bs }, { "damping", p.dm },
                                     { "dampFreq", p.df }, { "lowCut", p.lc }, { "density", p.den }, { "modulation", p.mod }, { "width", p.wid } } });
        return v;
    }();
    return presets;
}

void PlateReverbProcessor::applyFactoryPreset (int index)
{
    const auto& list = factoryPresets();
    if (index < 0 || index >= (int) list.size()) return;
    for (const auto& [id, value] : list[(size_t) index].values)
        if (auto* p = state.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void PlateReverbProcessor::getStateInformation (MemoryBlock& destData)
{
    auto s = state.copyState();
    s.setProperty ("formatVersion", 1, nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, destData);
}

void PlateReverbProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (state.state.getType()))
            state.replaceState (ValueTree::fromXml (*xml));
}

AudioProcessorEditor* PlateReverbProcessor::createEditor() { return new PlateReverbEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new PlateReverbProcessor(); }
