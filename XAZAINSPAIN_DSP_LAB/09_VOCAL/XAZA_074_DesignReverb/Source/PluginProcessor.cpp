#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;
namespace cr = xaza::dsv;

AudioProcessorValueTreeState::ParameterLayout DesignReverbProcessor::createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout l;
    auto num = [] (const String& id, const String& name, NormalisableRange<float> r, float def, const String& unit, int decimals)
    {
        return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def,
                   AudioParameterFloatAttributes().withLabel (unit)
                       .withStringFromValueFunction ([unit, decimals] (float v, int) { return String (v, decimals) + (unit.isEmpty() ? "" : " " + unit); }));
    };
    auto skewed = [] (float a, float b, float step, float centre) { NormalisableRange<float> r (a, b, step); r.setSkewForCentre (centre); return r; };
    auto mul = [] (const char* id, const char* name, float def)
    {
        NormalisableRange<float> r (0.25f, 4.0f, 0.01f); r.setSkewForCentre (1.0f);
        return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def,
                   AudioParameterFloatAttributes().withLabel ("x").withStringFromValueFunction ([] (float v, int) { return "x" + String (v, 2); }));
    };
    auto hz = [] (const char* id, const char* name, float lo, float hi, float centre, float def)
    {
        NormalisableRange<float> r (lo, hi, 1.0f); r.setSkewForCentre (centre);
        return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def,
                   AudioParameterFloatAttributes().withLabel ("Hz").withStringFromValueFunction ([] (float v, int) { return v >= 1000.0f ? String (v / 1000.0f, 2) + " kHz" : String ((int) v) + " Hz"; }));
    };
    l.add (num ("decay", "Decay", skewed (0.3f, 20.0f, 0.01f, 2.5f), 2.0f, "s", 2));
    l.add (mul ("lowMul", "Low Decay", 1.3f));
    l.add (hz ("lowFreq", "Low Freq", 50.0f, 1000.0f, 250.0f, 250.0f));
    l.add (mul ("midMul", "Mid Decay", 1.0f));
    l.add (hz ("midFreq", "Mid Freq", 200.0f, 5000.0f, 1000.0f, 1000.0f));
    l.add (mul ("highMul", "High Decay", 0.6f));
    l.add (hz ("highFreq", "High Freq", 1000.0f, 16000.0f, 4000.0f, 4000.0f));
    l.add (num ("space", "Space", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 60.0f, "%", 0));
    l.add (num ("diffusion", "Diffusion", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 70.0f, "%", 0));
    l.add (num ("modulation", "Modulation", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 30.0f, "%", 0));
    l.add (num ("predelay", "Predelay", skewed (0.0f, 250.0f, 0.1f, 40.0f), 10.0f, "ms", 1));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "lowCut", 1 }, "Low Cut", skewed (20.0f, 500.0f, 1.0f, 100.0f), 60.0f,
               AudioParameterFloatAttributes().withLabel ("Hz").withStringFromValueFunction ([] (float v, int) { return v <= 20.5f ? String ("Off") : String ((int) v) + " Hz"; })));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "highCut", 1 }, "High Cut", skewed (2000.0f, 20000.0f, 1.0f, 8000.0f), 16000.0f,
               AudioParameterFloatAttributes().withLabel ("Hz").withStringFromValueFunction ([] (float v, int) { return v >= 19900.0f ? String ("Off") : String (v / 1000.0f, 1) + " kHz"; })));
    l.add (num ("width", "Width", NormalisableRange<float> (0.0f, 150.0f, 0.1f), 100.0f, "%", 0));
    l.add (num ("mix", "Mix", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 25.0f, "%", 0));
    l.add (num ("output", "Output", NormalisableRange<float> (-18.0f, 12.0f, 0.01f), 0.0f, "dB", 1));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "freeze", 1 }, "Freeze", StringArray { "Off", "On" }, 0));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "bypass", 1 }, "Bypass", false));
    return l;
}

DesignReverbProcessor::DesignReverbProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "XazaDesignReverb", createLayout())
{
    bypassParam = dynamic_cast<AudioParameterBool*> (state.getParameter ("bypass"));
    engine.prepare (48000.0);
}

bool DesignReverbProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo()) return false;
    const auto in = layouts.getMainInputChannelSet();
    return in == out || (in == AudioChannelSet::mono() && out == AudioChannelSet::stereo());
}

cr::Settings DesignReverbProcessor::settings() const
{
    auto v = [this] (const char* id) { return state.getRawParameterValue (id)->load(); };
    cr::Settings s;
    s.decay = v ("decay"); s.lowMul = v ("lowMul"); s.lowFreq = v ("lowFreq"); s.midMul = v ("midMul"); s.midFreq = v ("midFreq");
    s.highMul = v ("highMul"); s.highFreq = v ("highFreq"); s.space = v ("space") * 0.01f; s.diffusion = v ("diffusion") * 0.01f;
    s.modulation = v ("modulation") * 0.01f; s.predelayMs = v ("predelay"); s.lowCut = v ("lowCut"); s.highCut = v ("highCut");
    s.width = v ("width") * 0.01f; s.mix = v ("mix") * 0.01f; s.freeze = v ("freeze") > 0.5f;
    return s;
}

void DesignReverbProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    preparedRate = sampleRate;
    engine.prepare (sampleRate);
    setLatencySamples (0);
    bypassMix.prepare (sampleRate, 0.02, bypassParam->get() ? 1.0 : 0.0);
    outGain.prepare (sampleRate, 0.02, xaza::dsp::dbToGain (state.getRawParameterValue ("output")->load()));
    for (auto& d : dryScratch) d.assign ((size_t) jmax (16, samplesPerBlock), 0.0f);
    engine.setSettings (settings());
    engine.reset();
}

void DesignReverbProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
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
    engine.setSettings (settings());
    engine.process (io, outCh, n);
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

const std::vector<DesignReverbProcessor::FactoryPreset>& DesignReverbProcessor::factoryPresets()
{
    // decay s, low x, low Hz, mid x, mid Hz, high x, high Hz, space %, diffusion %, modulation %, predelay ms, low cut, high cut, width %, mix %
    struct P { const char* name; float dc, lm, lf, mm, mf, hm, hf, sp, df, md, pre, lc, hc, wi, mx; };
    static const P list[] = {
        { "Init",                2.0f, 1.3f, 250, 1.0f, 1000, 0.6f, 4000, 60, 70, 30, 10,  60, 16000, 100, 25 },
        { "Natural Hall",        2.6f, 1.4f, 300, 1.0f, 1000, 0.5f, 3500, 85, 80, 25, 25,  40, 14000, 120, 25 },
        { "Vocal Plate-like",    1.6f, 0.7f, 300, 1.2f, 2500, 0.8f, 8000, 40, 90, 20,  5, 150, 18000, 100, 22 },
        { "Tight Drum Room",     0.6f, 1.0f, 200, 1.0f, 1000, 0.6f, 5000, 20, 60, 10,  0,  80, 12000, 100, 18 },
        { "Dark Cathedral",      7.0f, 1.6f, 250, 1.0f, 1000, 0.3f, 2500, 100, 85, 35, 40, 30,  9000, 130, 30 },
        { "Mid Bloom",           1.5f, 0.6f, 200, 3.0f, 1200, 0.5f, 5000, 70, 80, 30, 20, 100, 15000, 110, 25 },
        { "Bright Air",          2.2f, 0.5f, 400, 1.0f, 1000, 1.8f, 6000, 60, 85, 40, 15, 200, 20000, 130, 20 },
        { "Ambient Wash",       12.0f, 1.2f, 250, 1.0f, 1000, 0.7f, 5000, 100, 95, 60, 60, 80, 12000, 140, 40 },
    };
    static const std::vector<FactoryPreset> presets = []
    {
        std::vector<FactoryPreset> v;
        for (const auto& p : list)
            v.push_back ({ p.name, { { "decay", p.dc }, { "lowMul", p.lm }, { "lowFreq", p.lf }, { "midMul", p.mm }, { "midFreq", p.mf }, { "highMul", p.hm },
                                     { "highFreq", p.hf }, { "space", p.sp }, { "diffusion", p.df }, { "modulation", p.md }, { "predelay", p.pre },
                                     { "lowCut", p.lc }, { "highCut", p.hc }, { "width", p.wi }, { "mix", p.mx }, { "freeze", 0.0f } } });
        return v;
    }();
    return presets;
}

void DesignReverbProcessor::applyFactoryPreset (int index)
{
    const auto& list = factoryPresets();
    if (index < 0 || index >= (int) list.size()) return;
    for (const auto& [id, value] : list[(size_t) index].values)
        if (auto* p = state.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void DesignReverbProcessor::getStateInformation (MemoryBlock& destData)
{
    auto s = state.copyState();
    s.setProperty ("formatVersion", 1, nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, destData);
}

void DesignReverbProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (state.state.getType()))
            state.replaceState (ValueTree::fromXml (*xml));
}

AudioProcessorEditor* DesignReverbProcessor::createEditor() { return new DesignReverbEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new DesignReverbProcessor(); }
