#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;
namespace cr = xaza::crv;

AudioProcessorValueTreeState::ParameterLayout ClassicReverbProcessor::createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout l;
    auto num = [] (const String& id, const String& name, NormalisableRange<float> r, float def, const String& unit, int decimals)
    {
        return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def,
                   AudioParameterFloatAttributes().withLabel (unit)
                       .withStringFromValueFunction ([unit, decimals] (float v, int) { return String (v, decimals) + (unit.isEmpty() ? "" : " " + unit); }));
    };
    auto skewed = [] (float a, float b, float step, float centre) { NormalisableRange<float> r (a, b, step); r.setSkewForCentre (centre); return r; };
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "mode", 1 }, "Mode", StringArray { "Room", "Chamber", "Hall", "Plate", "Ambience" }, 2));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "colour", 1 }, "Colour", StringArray { "Clean", "Warm", "Dark" }, 0));
    l.add (num ("mix", "Mix", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 30.0f, "%", 0));
    l.add (num ("predelay", "Predelay", skewed (0.0f, 250.0f, 0.1f, 30.0f), 10.0f, "ms", 1));
    l.add (num ("decay", "Decay", skewed (0.2f, 20.0f, 0.01f, 2.5f), 2.5f, "s", 2));
    l.add (num ("size", "Size", NormalisableRange<float> (50.0f, 150.0f, 1.0f), 100.0f, "%", 0));
    l.add (num ("bassMult", "Bass Mult", skewed (0.5f, 2.0f, 0.01f, 1.0f), 1.0f, "x", 2));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "highCut", 1 }, "High Cut", skewed (1000.0f, 20000.0f, 1.0f, 6000.0f), 8000.0f,
               AudioParameterFloatAttributes().withLabel ("Hz").withStringFromValueFunction ([] (float v, int) { return v >= 19900.0f ? String ("Off") : v >= 1000.0f ? String (v / 1000.0f, 1) + " kHz" : String ((int) v) + " Hz"; })));
    l.add (num ("lowCut", "Low Cut", skewed (20.0f, 500.0f, 1.0f, 100.0f), 20.0f, "Hz", 0));
    l.add (num ("modRate", "Mod Rate", skewed (0.1f, 5.0f, 0.01f, 1.0f), 0.8f, "Hz", 2));
    l.add (num ("modDepth", "Mod Depth", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 30.0f, "%", 0));
    l.add (num ("early", "Early/Late", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 50.0f, "%", 0));
    l.add (num ("width", "Width", NormalisableRange<float> (0.0f, 150.0f, 0.1f), 100.0f, "%", 0));
    l.add (num ("output", "Output", NormalisableRange<float> (-18.0f, 12.0f, 0.01f), 0.0f, "dB", 1));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "bypass", 1 }, "Bypass", false));
    return l;
}

ClassicReverbProcessor::ClassicReverbProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "XazaClassicReverb", createLayout())
{
    bypassParam = dynamic_cast<AudioParameterBool*> (state.getParameter ("bypass"));
    engine.prepare (48000.0);
}

bool ClassicReverbProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo()) return false;
    const auto in = layouts.getMainInputChannelSet();
    return in == out || (in == AudioChannelSet::mono() && out == AudioChannelSet::stereo());
}

cr::Settings ClassicReverbProcessor::settings() const
{
    auto v = [this] (const char* id) { return state.getRawParameterValue (id)->load(); };
    cr::Settings s;
    s.mode = (cr::Mode) jlimit (0, 4, (int) v ("mode"));
    s.colour = (cr::Colour) jlimit (0, 2, (int) v ("colour"));
    s.mix = v ("mix") * 0.01f; s.predelayMs = v ("predelay"); s.decaySec = v ("decay"); s.size = v ("size") * 0.01f;
    s.bassMult = v ("bassMult"); s.highCutHz = v ("highCut"); s.lowCutHz = v ("lowCut");
    s.modRate = v ("modRate"); s.modDepth = v ("modDepth") * 0.01f; s.early = v ("early") * 0.01f; s.width = v ("width") * 0.01f;
    return s;
}

void ClassicReverbProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    preparedRate = sampleRate;
    engine.prepare (sampleRate);
    setLatencySamples (0);
    bypassMix.prepare (sampleRate, 0.02, bypassParam->get() ? 1.0 : 0.0);
    outGain.prepare (sampleRate, 0.02, xaza::dsp::dbToGain (state.getRawParameterValue ("output")->load()));
    for (auto& d : dryScratch) d.assign ((size_t) jmax (16, samplesPerBlock), 0.0f);
}

void ClassicReverbProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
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

const std::vector<ClassicReverbProcessor::FactoryPreset>& ClassicReverbProcessor::factoryPresets()
{
    // mode, colour, mix %, predelay ms, decay s, size %, bass x, high cut Hz, low cut Hz, mod rate, mod depth %, early %, width %
    struct P { const char* name; float mode, col, mix, pre, dec, size, bass, hc, lc, mr, md, er, wid; };
    static const P list[] = {
        { "Init",            2, 0, 30, 10, 2.5f, 100, 1.0f,  8000,  20, 0.8f, 30, 50, 100 },
        { "Vocal Plate",     3, 0, 25, 30, 1.8f, 100, 0.8f,  9000, 150, 0.6f, 25,  0, 110 },
        { "Drum Room",       0, 1, 20,  0, 0.8f,  90, 1.0f,  7000,  80, 0.5f, 15, 70, 100 },
        { "Large Hall",      2, 0, 30, 25, 3.8f, 130, 1.3f,  6500,  40, 0.7f, 35, 40, 120 },
        { "Warm Chamber",    1, 1, 28, 15, 2.2f, 100, 1.2f,  6000,  60, 0.8f, 30, 50, 100 },
        { "Dark Ambience",   4, 2, 35,  5, 1.0f,  80, 1.0f,  4000, 100, 1.2f, 40, 60, 130 },
        { "Long Pad", 2, 1, 45, 60, 12.0f, 150, 1.5f, 5000, 80, 0.4f, 60, 10, 140 },
        { "Snare Plate",     3, 1, 22, 10, 1.3f,  90, 0.7f, 10000, 200, 0.9f, 20,  0, 100 },
    };
    static const std::vector<FactoryPreset> presets = []
    {
        std::vector<FactoryPreset> v;
        for (const auto& p : list)
            v.push_back ({ p.name, { { "mode", p.mode }, { "colour", p.col }, { "mix", p.mix }, { "predelay", p.pre }, { "decay", p.dec }, { "size", p.size },
                                     { "bassMult", p.bass }, { "highCut", p.hc }, { "lowCut", p.lc }, { "modRate", p.mr }, { "modDepth", p.md }, { "early", p.er }, { "width", p.wid } } });
        return v;
    }();
    return presets;
}

void ClassicReverbProcessor::applyFactoryPreset (int index)
{
    const auto& list = factoryPresets();
    if (index < 0 || index >= (int) list.size()) return;
    for (const auto& [id, value] : list[(size_t) index].values)
        if (auto* p = state.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void ClassicReverbProcessor::getStateInformation (MemoryBlock& destData)
{
    auto s = state.copyState();
    s.setProperty ("formatVersion", 1, nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, destData);
}

void ClassicReverbProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (state.state.getType()))
            state.replaceState (ValueTree::fromXml (*xml));
}

AudioProcessorEditor* ClassicReverbProcessor::createEditor() { return new ClassicReverbEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ClassicReverbProcessor(); }
