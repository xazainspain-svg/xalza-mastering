#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;
using xaza::chd::Params;

AudioProcessorValueTreeState::ParameterLayout CharacterDriveProcessor::createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout l;
    auto num = [] (const String& id, const String& name, NormalisableRange<float> r, float def, const String& unit, int decimals)
    {
        return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def,
                   AudioParameterFloatAttributes().withLabel (unit)
                       .withStringFromValueFunction ([unit, decimals] (float v, int) { return String (v, decimals) + (unit.isEmpty() ? "" : " " + unit); }));
    };
    l.add (num ("drive", "Drive", NormalisableRange<float> (0.0f, 36.0f, 0.01f), 12.0f, "dB", 1));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "style", 1 }, "Style", StringArray { "Soft", "Hard", "Asym", "Diode" }, 0));
    NormalisableRange<float> lc (20.0f, 500.0f, 0.1f); lc.setSkewForCentre (100.0f);
    l.add (num ("lowCut", "Low Cut", lc, 20.0f, "Hz", 0));
    NormalisableRange<float> hc (2000.0f, 20000.0f, 1.0f); hc.setSkewForCentre (7000.0f);
    l.add (num ("highCut", "High Cut", hc, 20000.0f, "Hz", 0));
    l.add (num ("tone", "Tone", NormalisableRange<float> (-6.0f, 6.0f, 0.01f), 0.0f, "dB", 1));
    l.add (num ("mix", "Mix", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f, "%", 0));
    l.add (num ("output", "Output", NormalisableRange<float> (-12.0f, 12.0f, 0.01f), 0.0f, "dB", 1));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "bypass", 1 }, "Bypass", false));
    return l;
}

CharacterDriveProcessor::CharacterDriveProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "XazaCharacterDrive", createLayout())
{
    bypassParam = dynamic_cast<AudioParameterBool*> (state.getParameter ("bypass"));
}

bool CharacterDriveProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo()) return false;
    return layouts.getMainInputChannelSet() == out;
}

Params CharacterDriveProcessor::readParams() const
{
    auto v = [this] (const String& id) { return state.getRawParameterValue (id)->load(); };
    Params p;
    p.driveDb = v ("drive"); p.mix = v ("mix") / 100.0;
    p.style = (xaza::chd::Style) jlimit (0, 3, (int) v ("style"));
    p.lowCutHz = v ("lowCut"); p.highCutHz = v ("highCut"); p.toneDb = v ("tone");
    p.outputDb = v ("output");
    return p;
}

void CharacterDriveProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, jmax (16, samplesPerBlock), jmax (1, getTotalNumOutputChannels()));
    engine.snapParams (readParams());
    setLatencySamples (engine.latency());
    bypassDelay.prepare (2, engine.latency()); bypassDelay.setDelay (engine.latency());
    bypassMix.prepare (sampleRate, 0.02, bypassParam->get() ? 1.0 : 0.0);
    for (auto& d : dryScratch) d.assign ((size_t) jmax (16, samplesPerBlock), 0.0f);
}

void CharacterDriveProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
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

const std::vector<CharacterDriveProcessor::FactoryPreset>& CharacterDriveProcessor::factoryPresets()
{
    // drive dB, style (0 Soft, 1 Hard, 2 Asym, 3 Diode), low cut Hz, high cut Hz, tone dB, mix %, output dB
    struct P { const char* name; float dr, st, lc, hc, tone, mix, out; };
    static const P list[] = {
        { "Init",            12, 0, 20,  20000, 0,  100, 0 },
        { "Warm Soft",       9,  0, 20,  16000, -1, 100, 0 },
        { "Hard Edge",       18, 1, 60,  20000, 1,  100, -2.0f },
        { "Asym Thickener",  15, 2, 40,  14000, 0,  70,  -1.0f },
        { "Diode Bite",      21, 3, 80,  12000, 2,  80,  -2.0f },
        { "Parallel Crush",  33, 1, 100, 9000,  0,  30,  0 },
        { "Dark Drive",      24, 0, 30,  6000,  -3, 100, -3.0f },
        { "Vocal Grit",      15, 3, 150, 16000, 1.5f, 50, 0 },
    };
    static const std::vector<FactoryPreset> presets = []
    {
        std::vector<FactoryPreset> v;
        for (const auto& p : list)
            v.push_back ({ p.name, { { "drive", p.dr }, { "style", p.st }, { "lowCut", p.lc }, { "highCut", p.hc }, { "tone", p.tone }, { "mix", p.mix }, { "output", p.out } } });
        return v;
    }();
    return presets;
}

void CharacterDriveProcessor::applyFactoryPreset (int index)
{
    const auto& list = factoryPresets();
    if (index < 0 || index >= (int) list.size()) return;
    for (const auto& [id, value] : list[(size_t) index].values)
        if (auto* p = state.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void CharacterDriveProcessor::getStateInformation (MemoryBlock& destData)
{
    auto s = state.copyState();
    s.setProperty ("formatVersion", 1, nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, destData);
}

void CharacterDriveProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (state.state.getType()))
            state.replaceState (ValueTree::fromXml (*xml));
}

AudioProcessorEditor* CharacterDriveProcessor::createEditor() { return new CharacterDriveEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new CharacterDriveProcessor(); }
