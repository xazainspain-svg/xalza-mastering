#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;

AudioProcessorValueTreeState::ParameterLayout ABCompareProcessor::createLayout()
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
    auto choice = [] (const char* id, const char* name, StringArray items, int def) { return std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, items, def); };
    l.add (choice ("listen", "Listen", { "A (Mix)", "B (Reference)" }, 0));
    l.add (choice ("match", "Level Match", { "Off", "Short-Term", "Integrated" }, 1));
    l.add (num ("trim", "Reference Trim", -24.0f, 24.0f, 0.0f, "dB", 1));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "mono", 1 }, "Mono", false));
    l.add (num ("fade", "Switch Fade", 5.0f, 200.0f, 20.0f, "ms", 0, 40.0f));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "bypass", 1 }, "Bypass", false));
    return l;
}

ABCompareProcessor::ABCompareProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)
                                       .withInput ("Reference", AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "XazaABCompare", createLayout())
{
    bypassParam = dynamic_cast<AudioParameterBool*> (state.getParameter ("bypass"));
}

bool ABCompareProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo()) return false;
    if (layouts.getMainInputChannelSet() != out) return false;
    if (layouts.inputBuses.size() > 1)
    {
        const auto sc = layouts.getChannelSet (true, 1);
        if (! sc.isDisabled() && sc != AudioChannelSet::mono() && sc != AudioChannelSet::stereo()) return false;
    }
    return true;
}

xaza::abc::Params ABCompareProcessor::readParams() const
{
    auto v = [this] (const char* id) { return state.getRawParameterValue (id)->load(); };
    xaza::abc::Params p;
    p.listen = v ("listen") > 0.5f ? xaza::abc::Listen::B : xaza::abc::Listen::A;
    p.match = (xaza::abc::Match) jlimit (0, 2, (int) v ("match"));
    p.trimDb = v ("trim");
    p.mono = v ("mono") > 0.5f;
    p.fadeMs = v ("fade");
    return p;
}

void ABCompareProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, jmax (1, getMainBusNumOutputChannels()));
    engine.snapParams (readParams());
    setLatencySamples (0);
    bypassMix.prepare (sampleRate, 0.02, bypassParam->get() ? 1.0 : 0.0);
    for (auto& d : dryScratch) d.assign ((size_t) jmax (16, samplesPerBlock), 0.0f);
}

void ABCompareProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    const xazaui::VisualTap::Block visualBlock (visualTap, buffer);
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples(), chans = jmin (2, getMainBusNumOutputChannels());
    auto refBus = getBusCount (true) > 1 && getBus (true, 1)->isEnabled() ? getBusBuffer (buffer, true, 1) : AudioBuffer<float>();
    const int refChans = jmin (2, refBus.getNumChannels());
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
    const float* refPtrs[2] = { refChans > 0 ? refBus.getReadPointer (0) : nullptr, refChans > 1 ? refBus.getReadPointer (1) : nullptr };
    engine.process (ptrs, refChans > 0 ? refPtrs : nullptr, refChans, n);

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

const std::vector<ABCompareProcessor::FactoryPreset>& ABCompareProcessor::factoryPresets()
{
    // listen (0 A / 1 B), match (0 Off / 1 Short-Term / 2 Integrated), trim dB, mono, fade ms
    auto pr = [] (const char* name, float li, float ma, float tr, float mo, float fa)
    { return FactoryPreset { name, { { "listen", li }, { "match", ma }, { "trim", tr }, { "mono", mo }, { "fade", fa } } }; };
    static const std::vector<FactoryPreset> presets {
        pr ("Init (Short-Term Match)",   0, 1, 0, 0, 20),
        pr ("Integrated Match",          0, 2, 0, 0, 20),
        pr ("Raw Levels (No Match)",     0, 0, 0, 0, 20),
        pr ("Mono Check",                0, 1, 0, 1, 20),
        pr ("Slow Crossfade",            0, 1, 0, 0, 150),
        pr ("Reference -1 dB Under Mix", 0, 1, -1, 0, 20),
    };
    return presets;
}

void ABCompareProcessor::applyFactoryPreset (int index)
{
    const auto& list = factoryPresets();
    if (index < 0 || index >= (int) list.size()) return;
    for (const auto& [id, value] : list[(size_t) index].values)
        if (auto* p = state.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void ABCompareProcessor::getStateInformation (MemoryBlock& destData)
{
    auto s = state.copyState();
    s.setProperty ("formatVersion", 1, nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, destData);
}

void ABCompareProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (state.state.getType()))
            state.replaceState (ValueTree::fromXml (*xml));
}

AudioProcessorEditor* ABCompareProcessor::createEditor() { return new ABCompareEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ABCompareProcessor(); }
