#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;
namespace cr = xaza::drv;

AudioProcessorValueTreeState::ParameterLayout DenseReverbProcessor::createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout l;
    auto num = [] (const String& id, const String& name, NormalisableRange<float> r, float def, const String& unit, int decimals)
    {
        return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def,
                   AudioParameterFloatAttributes().withLabel (unit)
                       .withStringFromValueFunction ([unit, decimals] (float v, int) { return String (v, decimals) + (unit.isEmpty() ? "" : " " + unit); }));
    };
    auto skewed = [] (float a, float b, float step, float centre) { NormalisableRange<float> r (a, b, step); r.setSkewForCentre (centre); return r; };
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "space", 1 }, "Space", StringArray { "Studio", "Hall", "Cathedral", "Chamber" }, 1));
    l.add (num ("mix", "Mix", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 25.0f, "%", 0));
    l.add (num ("predelay", "Predelay", skewed (0.0f, 200.0f, 0.1f, 30.0f), 0.0f, "ms", 1));
    l.add (num ("decay", "Decay", skewed (0.2f, 20.0f, 0.01f, 2.5f), 2.2f, "s", 2));
    l.add (num ("size", "Size", skewed (50.0f, 200.0f, 1.0f, 100.0f), 100.0f, "%", 0));
    l.add (num ("lowMult", "Low Decay", skewed (0.25f, 3.0f, 0.01f, 1.0f), 1.2f, "x", 2));
    l.add (num ("lowFreq", "Low Freq", skewed (60.0f, 1000.0f, 1.0f, 250.0f), 250.0f, "Hz", 0));
    l.add (num ("highMult", "High Decay", skewed (0.1f, 1.5f, 0.01f, 0.6f), 0.6f, "x", 2));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "highFreq", 1 }, "High Freq", skewed (1000.0f, 16000.0f, 1.0f, 4000.0f), 4000.0f,
               AudioParameterFloatAttributes().withLabel ("Hz").withStringFromValueFunction ([] (float v, int) { return String (v / 1000.0f, 1) + " kHz"; })));
    l.add (num ("diffusion", "Diffusion", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 70.0f, "%", 0));
    l.add (num ("modulation", "Modulation", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 30.0f, "%", 0));
    l.add (num ("early", "Early Level", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 70.0f, "%", 0));
    l.add (num ("late", "Late Level", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 80.0f, "%", 0));
    l.add (num ("width", "Width", NormalisableRange<float> (0.0f, 150.0f, 0.1f), 100.0f, "%", 0));
    l.add (num ("output", "Output", NormalisableRange<float> (-18.0f, 12.0f, 0.01f), 0.0f, "dB", 1));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "bypass", 1 }, "Bypass", false));
    return l;
}

DenseReverbProcessor::DenseReverbProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "XazaDenseReverb", createLayout())
{
    bypassParam = dynamic_cast<AudioParameterBool*> (state.getParameter ("bypass"));
    engine.prepare (48000.0);
}

bool DenseReverbProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo()) return false;
    const auto in = layouts.getMainInputChannelSet();
    return in == out || (in == AudioChannelSet::mono() && out == AudioChannelSet::stereo());
}

cr::Settings DenseReverbProcessor::settings() const
{
    auto v = [this] (const char* id) { return state.getRawParameterValue (id)->load(); };
    cr::Settings s;
    s.space = (cr::Space) jlimit (0, 3, (int) v ("space"));
    s.mix = v ("mix") * 0.01f; s.predelayMs = v ("predelay"); s.decaySec = v ("decay"); s.size = v ("size") * 0.01f;
    s.lowMult = v ("lowMult"); s.lowFreq = v ("lowFreq"); s.highMult = v ("highMult"); s.highFreq = v ("highFreq");
    s.diffusion = v ("diffusion") * 0.01f; s.modulation = v ("modulation") * 0.01f;
    s.earlyLevel = v ("early") * 0.01f; s.lateLevel = v ("late") * 0.01f; s.width = v ("width") * 0.01f;
    return s;
}

void DenseReverbProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    preparedRate = sampleRate;
    engine.prepare (sampleRate);
    setLatencySamples (0);
    bypassMix.prepare (sampleRate, 0.02, bypassParam->get() ? 1.0 : 0.0);
    outGain.prepare (sampleRate, 0.02, xaza::dsp::dbToGain (state.getRawParameterValue ("output")->load()));
    for (auto& d : dryScratch) d.assign ((size_t) jmax (16, samplesPerBlock), 0.0f);
}

void DenseReverbProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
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

const std::vector<DenseReverbProcessor::FactoryPreset>& DenseReverbProcessor::factoryPresets()
{
    // space, mix %, predelay, decay, size %, low x, low Hz, high x, high Hz, diffusion %, modulation %, early %, late %, width %
    struct P { const char* name; float sp, mix, pre, dec, size, lm, lf, hm, hf, dif, mod, er, lt, wid; };
    static const P list[] = {
        { "Init",              1, 25,  0, 2.2f, 100, 1.2f, 250, 0.6f, 4000, 70, 30, 70, 80, 100 },
        { "Vocal Hall",        1, 22, 30, 2.4f, 100, 1.0f, 300, 0.5f, 5000, 75, 35, 50, 85, 110 },
        { "Small Studio",      0, 18,  0, 0.6f,  90, 1.1f, 200, 0.7f, 6000, 60, 15, 90, 60, 100 },
        { "Cathedral",         2, 35, 20, 7.5f, 150, 1.4f, 200, 0.4f, 3500, 80, 25, 50, 90, 130 },
        { "Drum Chamber",      3, 20,  0, 1.1f, 100, 0.8f, 300, 0.7f, 7000, 65, 10, 80, 70, 100 },
        { "Piano Hall",        1, 25, 15, 2.8f, 120, 1.3f, 250, 0.6f, 4500, 75, 20, 60, 80, 120 },
        { "Strings Large",     2, 30, 25, 4.5f, 130, 1.2f, 250, 0.5f, 4000, 80, 30, 40, 90, 130 },
        { "Dark Room",         0, 25,  5, 1.0f, 110, 1.5f, 400, 0.3f, 2500, 70, 20, 70, 70, 100 },
    };
    static const std::vector<FactoryPreset> presets = []
    {
        std::vector<FactoryPreset> v;
        for (const auto& p : list)
            v.push_back ({ p.name, { { "space", p.sp }, { "mix", p.mix }, { "predelay", p.pre }, { "decay", p.dec }, { "size", p.size }, { "lowMult", p.lm }, { "lowFreq", p.lf },
                                     { "highMult", p.hm }, { "highFreq", p.hf }, { "diffusion", p.dif }, { "modulation", p.mod }, { "early", p.er }, { "late", p.lt }, { "width", p.wid } } });
        return v;
    }();
    return presets;
}

void DenseReverbProcessor::applyFactoryPreset (int index)
{
    const auto& list = factoryPresets();
    if (index < 0 || index >= (int) list.size()) return;
    for (const auto& [id, value] : list[(size_t) index].values)
        if (auto* p = state.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void DenseReverbProcessor::getStateInformation (MemoryBlock& destData)
{
    auto s = state.copyState();
    s.setProperty ("formatVersion", 1, nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, destData);
}

void DenseReverbProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (state.state.getType()))
            state.replaceState (ValueTree::fromXml (*xml));
}

AudioProcessorEditor* DenseReverbProcessor::createEditor() { return new DenseReverbEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new DenseReverbProcessor(); }
