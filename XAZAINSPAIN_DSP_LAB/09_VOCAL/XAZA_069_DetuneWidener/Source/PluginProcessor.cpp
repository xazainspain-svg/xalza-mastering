#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;
namespace cr = xaza::dtw;

AudioProcessorValueTreeState::ParameterLayout DetuneWidenerProcessor::createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout l;
    auto num = [] (const String& id, const String& name, NormalisableRange<float> r, float def, const String& unit, int decimals)
    {
        return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def,
                   AudioParameterFloatAttributes().withLabel (unit)
                       .withStringFromValueFunction ([unit, decimals] (float v, int) { return String (v, decimals) + (unit.isEmpty() ? "" : " " + unit); }));
    };
    auto skewed = [] (float a, float b, float step, float centre) { NormalisableRange<float> r (a, b, step); r.setSkewForCentre (centre); return r; };
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "style", 1 }, "Style", StringArray { "Fixed", "Spread", "Drift" }, 0));
    l.add (num ("detune", "Detune", NormalisableRange<float> (0.0f, 30.0f, 0.01f), 9.0f, "cents", 1));
    l.add (num ("delay", "Delay", NormalisableRange<float> (0.0f, 30.0f, 0.01f), 8.0f, "ms", 1));
    l.add (num ("focus", "Focus", skewed (20.0f, 1000.0f, 1.0f, 200.0f), 150.0f, "Hz", 0));
    l.add (num ("width", "Width", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f, "%", 0));
    l.add (num ("mix", "Mix", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 50.0f, "%", 0));
    l.add (num ("output", "Output", NormalisableRange<float> (-18.0f, 12.0f, 0.01f), 0.0f, "dB", 1));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "bypass", 1 }, "Bypass", false));
    return l;
}

DetuneWidenerProcessor::DetuneWidenerProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "XazaDetuneWidener", createLayout())
{
    bypassParam = dynamic_cast<AudioParameterBool*> (state.getParameter ("bypass"));
    engine.prepare (48000.0);
}

bool DetuneWidenerProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo()) return false;
    const auto in = layouts.getMainInputChannelSet();
    return in == out || (in == AudioChannelSet::mono() && out == AudioChannelSet::stereo());
}

cr::Settings DetuneWidenerProcessor::settings() const
{
    auto v = [this] (const char* id) { return state.getRawParameterValue (id)->load(); };
    cr::Settings s;
    s.style = (cr::Style) jlimit (0, 2, (int) v ("style"));
    s.detuneCents = v ("detune"); s.delayMs = v ("delay"); s.focusHz = v ("focus");
    s.width = v ("width") * 0.01f; s.mix = v ("mix") * 0.01f;
    return s;
}

void DetuneWidenerProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    preparedRate = sampleRate;
    engine.prepare (sampleRate);
    setLatencySamples (0);
    bypassMix.prepare (sampleRate, 0.02, bypassParam->get() ? 1.0 : 0.0);
    outGain.prepare (sampleRate, 0.02, xaza::dsp::dbToGain (state.getRawParameterValue ("output")->load()));
    for (auto& d : dryScratch) d.assign ((size_t) jmax (16, samplesPerBlock), 0.0f);
    monoScratch.assign ((size_t) jmax (16, samplesPerBlock), 0.0f);
    engine.setSettings (settings());
    engine.reset();
}

void DetuneWidenerProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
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
    if ((int) monoScratch.size() < n) monoScratch.resize ((size_t) n);
    if (outCh == 1) std::copy (io[0], io[0] + n, monoScratch.begin());
    engine.setSettings (settings());
    engine.process (io[0], outCh > 1 ? io[1] : monoScratch.data(), n);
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

const std::vector<DetuneWidenerProcessor::FactoryPreset>& DetuneWidenerProcessor::factoryPresets()
{
    // style, detune cents, delay ms, focus Hz, width %, mix %
    struct P { const char* name; float st, dt, dl, fo, wi, mx; };
    static const P list[] = {
        { "Init",           0,  9.0f,  8.0f, 150, 100, 50 },
        { "Subtle Vocal",   0,  5.0f,  6.0f, 200, 100, 30 },
        { "Wide Doubler",   1, 12.0f, 12.0f, 150, 100, 45 },
        { "Chorus Drift",   2, 15.0f, 10.0f, 120, 100, 50 },
        { "Guitar Wall",    1, 18.0f, 18.0f, 180, 100, 55 },
        { "Synth Spread",   1, 22.0f,  9.0f, 100, 100, 50 },
        { "Keep Bass Mono", 0, 10.0f,  8.0f, 400, 100, 45 },
        { "Narrow Thicken", 2,  8.0f,  4.0f, 150,  50, 40 },
    };
    static const std::vector<FactoryPreset> presets = []
    {
        std::vector<FactoryPreset> v;
        for (const auto& p : list)
            v.push_back ({ p.name, { { "style", p.st }, { "detune", p.dt }, { "delay", p.dl }, { "focus", p.fo }, { "width", p.wi }, { "mix", p.mx } } });
        return v;
    }();
    return presets;
}

void DetuneWidenerProcessor::applyFactoryPreset (int index)
{
    const auto& list = factoryPresets();
    if (index < 0 || index >= (int) list.size()) return;
    for (const auto& [id, value] : list[(size_t) index].values)
        if (auto* p = state.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void DetuneWidenerProcessor::getStateInformation (MemoryBlock& destData)
{
    auto s = state.copyState();
    s.setProperty ("formatVersion", 1, nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, destData);
}

void DetuneWidenerProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (state.state.getType()))
            state.replaceState (ValueTree::fromXml (*xml));
}

AudioProcessorEditor* DetuneWidenerProcessor::createEditor() { return new DetuneWidenerEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new DetuneWidenerProcessor(); }
