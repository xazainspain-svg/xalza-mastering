#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;
using xaza::twd::Params;

AudioProcessorValueTreeState::ParameterLayout TwinDriveProcessor::createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout l;
    auto num = [] (const String& id, const String& name, NormalisableRange<float> r, float def, const String& unit, int decimals)
    {
        return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def,
                   AudioParameterFloatAttributes().withLabel (unit)
                       .withStringFromValueFunction ([unit, decimals] (float v, int) { return String (v, decimals) + (unit.isEmpty() ? "" : " " + unit); }));
    };
    const StringArray foci { "Low", "Full", "High" };
    l.add (num ("even", "Even Drive", NormalisableRange<float> (-12.0f, 24.0f, 0.01f), 0.0f, "dB", 1));
    l.add (num ("evenMix", "Even Amount", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 50.0f, "%", 0));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "evenFocus", 1 }, "Even Focus", foci, 1));
    l.add (num ("odd", "Odd Drive", NormalisableRange<float> (-12.0f, 24.0f, 0.01f), 0.0f, "dB", 1));
    l.add (num ("oddMix", "Odd Amount", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 0.0f, "%", 0));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "oddFocus", 1 }, "Odd Focus", foci, 1));
    l.add (num ("output", "Output", NormalisableRange<float> (-12.0f, 12.0f, 0.01f), 0.0f, "dB", 1));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "bypass", 1 }, "Bypass", false));
    return l;
}

TwinDriveProcessor::TwinDriveProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "XazaTwinDrive", createLayout())
{
    bypassParam = dynamic_cast<AudioParameterBool*> (state.getParameter ("bypass"));
}

bool TwinDriveProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo()) return false;
    return layouts.getMainInputChannelSet() == out;
}

Params TwinDriveProcessor::readParams() const
{
    auto v = [this] (const String& id) { return state.getRawParameterValue (id)->load(); };
    Params p;
    p.evenDb = v ("even"); p.evenMix = v ("evenMix") / 100.0; p.evenFocus = (xaza::twd::Focus) jlimit (0, 2, (int) v ("evenFocus"));
    p.oddDb = v ("odd"); p.oddMix = v ("oddMix") / 100.0; p.oddFocus = (xaza::twd::Focus) jlimit (0, 2, (int) v ("oddFocus"));
    p.outputDb = v ("output");
    return p;
}

void TwinDriveProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, jmax (16, samplesPerBlock), jmax (1, getTotalNumOutputChannels()));
    engine.snapParams (readParams());
    setLatencySamples (engine.latency());
    bypassDelay.prepare (2, engine.latency()); bypassDelay.setDelay (engine.latency());
    bypassMix.prepare (sampleRate, 0.02, bypassParam->get() ? 1.0 : 0.0);
    for (auto& d : dryScratch) d.assign ((size_t) jmax (16, samplesPerBlock), 0.0f);
}

void TwinDriveProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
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

const std::vector<TwinDriveProcessor::FactoryPreset>& TwinDriveProcessor::factoryPresets()
{
    // even dB, even %, even focus (0 Low, 1 Full, 2 High), odd dB, odd %, odd focus, output dB
    struct P { const char* name; float ed, em, ef, od, om, of, out; };
    static const P list[] = {
        { "Init",               0,  50, 1, 0,  0,  1, 0 },
        { "Warm Bus",           6,  40, 1, 0,  15, 1, 0 },
        { "Low Body",           12, 60, 0, 0,  0,  1, 0 },
        { "Top Sheen",          6,  35, 2, 0,  0,  1, 0 },
        { "Odd Grit",           -6, 0,  1, 12, 60, 1, -0.5f },
        { "Even Low, Odd High", 12, 50, 0, 9,  40, 2, 0 },
        { "Subtle Glue",        0,  25, 1, 0,  25, 1, 0 },
        { "Drive Both",         18, 70, 1, 15, 60, 1, -1.0f },
    };
    static const std::vector<FactoryPreset> presets = []
    {
        std::vector<FactoryPreset> v;
        for (const auto& p : list)
            v.push_back ({ p.name, { { "even", p.ed }, { "evenMix", p.em }, { "evenFocus", p.ef }, { "odd", p.od }, { "oddMix", p.om }, { "oddFocus", p.of }, { "output", p.out } } });
        return v;
    }();
    return presets;
}

void TwinDriveProcessor::applyFactoryPreset (int index)
{
    const auto& list = factoryPresets();
    if (index < 0 || index >= (int) list.size()) return;
    for (const auto& [id, value] : list[(size_t) index].values)
        if (auto* p = state.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void TwinDriveProcessor::getStateInformation (MemoryBlock& destData)
{
    auto s = state.copyState();
    s.setProperty ("formatVersion", 1, nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, destData);
}

void TwinDriveProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (state.state.getType()))
            state.replaceState (ValueTree::fromXml (*xml));
}

AudioProcessorEditor* TwinDriveProcessor::createEditor() { return new TwinDriveEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new TwinDriveProcessor(); }
