#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;
using xaza::bde::Params;

AudioProcessorValueTreeState::ParameterLayout BandEnhancerProcessor::createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout l;
    auto num = [] (const String& id, const String& name, NormalisableRange<float> r, float def, const String& unit, int decimals)
    {
        return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def,
                   AudioParameterFloatAttributes().withLabel (unit)
                       .withStringFromValueFunction ([unit, decimals] (float v, int) { return String (v, decimals) + (unit.isEmpty() ? "" : " " + unit); }));
    };
    const float defF[] = { 80.0f, 250.0f, 1000.0f, 4000.0f, 12000.0f };
    for (int k = 0; k < xaza::bde::numBands; ++k)
    {
        const String n (k + 1);
        NormalisableRange<float> fr (20.0f, 20000.0f, 1.0f); fr.setSkewForCentre (1000.0f);
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { "f" + n, 1 }, "Band " + n + " Freq", fr, defF[k],
                   AudioParameterFloatAttributes().withLabel ("Hz")
                       .withStringFromValueFunction ([] (float v, int) { return v >= 1000.0f ? String (v / 1000.0f, v >= 10000.0f ? 1 : 2) + "k" : String (roundToInt (v)); })
                       .withValueFromStringFunction ([] (const String& t) { const float x = t.getFloatValue(); return t.containsIgnoreCase ("k") ? x * 1000.0f : x; })));
        l.add (num ("g" + n, "Band " + n + " Amount", NormalisableRange<float> (-6.0f, 12.0f, 0.01f), 0.0f, "dB", 1));
    }
    l.add (num ("width", "Width (Q)", NormalisableRange<float> (0.3f, 4.0f, 0.01f, 0.6f), 1.0f, "", 2));
    l.add (num ("drive", "Drive", NormalisableRange<float> (0.0f, 24.0f, 0.01f), 6.0f, "dB", 1));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "mode", 1 }, "Mode", StringArray { "Clean", "Soft", "Warm", "Rectify" }, 1));
    l.add (num ("mix", "Mix", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f, "%", 0));
    l.add (num ("output", "Output", NormalisableRange<float> (-12.0f, 12.0f, 0.01f), 0.0f, "dB", 1));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "bypass", 1 }, "Bypass", false));
    return l;
}

BandEnhancerProcessor::BandEnhancerProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "XazaBandEnhancer", createLayout())
{
    bypassParam = dynamic_cast<AudioParameterBool*> (state.getParameter ("bypass"));
}

bool BandEnhancerProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo()) return false;
    return layouts.getMainInputChannelSet() == out;
}

Params BandEnhancerProcessor::readParams() const
{
    auto v = [this] (const String& id) { return state.getRawParameterValue (id)->load(); };
    Params p;
    for (int k = 0; k < xaza::bde::numBands; ++k)
    {
        p.freqHz[(size_t) k] = v ("f" + String (k + 1));
        p.gainDb[(size_t) k] = v ("g" + String (k + 1));
    }
    p.width = v ("width"); p.driveDb = v ("drive");
    p.mode = (xaza::bde::Mode) jlimit (0, 3, (int) v ("mode"));
    p.mix = v ("mix") / 100.0; p.outputDb = v ("output");
    return p;
}

void BandEnhancerProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, jmax (16, samplesPerBlock), jmax (1, getTotalNumOutputChannels()));
    engine.snapParams (readParams());
    setLatencySamples (engine.latency());
    bypassDelay.prepare (2, engine.latency()); bypassDelay.setDelay (engine.latency());
    bypassMix.prepare (sampleRate, 0.02, bypassParam->get() ? 1.0 : 0.0);
    for (auto& d : dryScratch) d.assign ((size_t) jmax (16, samplesPerBlock), 0.0f);
}

void BandEnhancerProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    const xazaui::VisualTap::Block visualBlock (visualTap, buffer);
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples(), chans = jmin (2, buffer.getNumChannels());
    for (int c = getTotalNumInputChannels(); c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, n);
    if (n == 0) return;

    bypassMix.setTarget (bypassParam->get() ? 1.0 : 0.0);
    const bool bypassActive = bypassMix.isSmoothing() || bypassMix.getCurrent() > 0.0;
    // latency-compensated dry copy for bypass (the host timeline stays aligned)
    if (bypassActive && (int) dryScratch[0].size() < n)
        for (auto& d : dryScratch) d.resize ((size_t) n);   // only if the host exceeds the announced block size
    for (int c = 0; c < chans; ++c)
    {
        const float* src = buffer.getReadPointer (c);
        for (int i = 0; i < n; ++i)
        {
            const float d = bypassDelay.process (c, src[i]);
            if (bypassActive) dryScratch[(size_t) c][(size_t) i] = d;
        }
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

const std::vector<BandEnhancerProcessor::FactoryPreset>& BandEnhancerProcessor::factoryPresets()
{
    // band amounts dB (80 / 250 / 1k / 4k / 12k Hz by default), width, drive dB, mode (0 Clean, 1 Soft, 2 Warm, 3 Rectify), mix %, output dB
    struct P { const char* name; float g[5]; float w, dr, md, mix, out; };
    static const P list[] = {
        { "Init",            { 0, 0, 0, 0, 0 },   1.0f, 6,  1, 100, 0 },
        { "Air Sparkle",     { 0, 0, 0, 3, 8 },   1.2f, 9,  1, 100, -0.5f },
        { "Bass Weight",     { 8, 3, 0, 0, 0 },   1.0f, 12, 2, 100, -1.0f },
        { "Vocal Presence",  { 0, -2, 3, 6, 2 },  1.4f, 9,  2, 80,  0 },
        { "Snare Crack",     { 0, 4, 2, 6, 0 },   1.8f, 15, 3, 70,  -1.0f },
        { "Mix Glue",        { 2, 2, 2, 2, 2 },   0.7f, 6,  1, 60,  -0.5f },
        { "Clean Lift",      { 3, 0, 0, 2, 4 },   1.0f, 0,  0, 100, -1.0f },
        { "Even Thickener",  { 4, 6, 4, 0, 0 },   1.0f, 12, 3, 50,  -1.0f },
    };
    static const std::vector<FactoryPreset> presets = []
    {
        std::vector<FactoryPreset> v;
        for (const auto& p : list)
        {
            std::vector<std::pair<String, float>> vals { { "width", p.w }, { "drive", p.dr }, { "mode", p.md }, { "mix", p.mix }, { "output", p.out } };
            const float defF[] = { 80.0f, 250.0f, 1000.0f, 4000.0f, 12000.0f };
            for (int k = 0; k < 5; ++k) { vals.push_back ({ "g" + String (k + 1), p.g[k] }); vals.push_back ({ "f" + String (k + 1), defF[k] }); }
            v.push_back ({ p.name, vals });
        }
        return v;
    }();
    return presets;
}
void BandEnhancerProcessor::applyFactoryPreset (int index)
{
    const auto& list = factoryPresets();
    if (index < 0 || index >= (int) list.size()) return;
    for (const auto& [id, value] : list[(size_t) index].values)
        if (auto* p = state.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void BandEnhancerProcessor::getStateInformation (MemoryBlock& destData)
{
    auto s = state.copyState();
    s.setProperty ("formatVersion", 1, nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, destData);
}

void BandEnhancerProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (state.state.getType()))
            state.replaceState (ValueTree::fromXml (*xml));
}

AudioProcessorEditor* BandEnhancerProcessor::createEditor() { return new BandEnhancerEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new BandEnhancerProcessor(); }
