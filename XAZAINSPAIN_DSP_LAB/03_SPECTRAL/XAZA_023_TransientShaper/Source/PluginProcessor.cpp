#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;

AudioProcessorValueTreeState::ParameterLayout TransientShaperProcessor::createLayout()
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
    l.add (num ("attack", "Attack", -100.0f, 100.0f, 0.0f, "%", 0));
    l.add (num ("sustain", "Sustain", -100.0f, 100.0f, 0.0f, "%", 0));
    l.add (num ("atktime", "Attack Time", 1.0f, 50.0f, 10.0f, "ms", 1, 10.0f));
    l.add (num ("sustime", "Sustain Time", 30.0f, 2000.0f, 300.0f, "ms", 0, 300.0f));
    l.add (num ("range", "Range", 3.0f, 24.0f, 12.0f, "dB", 1));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "focus", 1 }, "Focus HPF", NormalisableRange<float> (0.0f, 500.0f, 1.0f, 0.5f), 0.0f,
                                                  AudioParameterFloatAttributes().withLabel ("Hz")
                                                      .withStringFromValueFunction ([] (float v, int) { return v < 20.0f ? String ("Off") : String ((int) v) + " Hz"; })));
    l.add (num ("link", "Stereo Link", 0.0f, 100.0f, 100.0f, "%", 0));
    l.add (num ("mix", "Mix", 0.0f, 100.0f, 100.0f, "%", 0));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "delta", 1 }, "Delta", false));
    l.add (num ("output", "Output", -24.0f, 12.0f, 0.0f, "dB", 2));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "bypass", 1 }, "Bypass", false));
    return l;
}

TransientShaperProcessor::TransientShaperProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "XazaTransientShaper", createLayout())
{
    bypassParam = dynamic_cast<AudioParameterBool*> (state.getParameter ("bypass"));
}

bool TransientShaperProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo()) return false;
    return layouts.getMainInputChannelSet() == out;
}

xaza::transient::Params TransientShaperProcessor::readParams() const
{
    auto v = [this] (const char* id) { return state.getRawParameterValue (id)->load(); };
    xaza::transient::Params p;
    p.attack = v ("attack") * 0.01;
    p.sustain = v ("sustain") * 0.01;
    p.attackTimeMs = v ("atktime");
    p.sustainTimeMs = v ("sustime");
    p.rangeDb = v ("range");
    p.focusHz = v ("focus");
    p.link = v ("link") * 0.01;
    p.mix = v ("mix") * 0.01;
    p.delta = v ("delta") > 0.5f;
    p.outputDb = v ("output");
    return p;
}

void TransientShaperProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, jmax (16, samplesPerBlock), jmax (1, getTotalNumOutputChannels()));
    engine.snapParams (readParams());
    setLatencySamples (0);
    bypassMix.prepare (sampleRate, 0.02, bypassParam->get() ? 1.0 : 0.0);
    for (auto& d : dryScratch) d.assign ((size_t) jmax (16, samplesPerBlock), 0.0f);
}

void TransientShaperProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    const xazaui::VisualTap::Block visualBlock (visualTap, buffer);
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples(), chans = jmin (2, buffer.getNumChannels());
    for (int c = getTotalNumInputChannels(); c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, n);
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

const std::vector<TransientShaperProcessor::FactoryPreset>& TransientShaperProcessor::factoryPresets()
{
    // attack %, sustain %, attack time ms, sustain time ms, range dB, focus Hz, mix %
    auto pr = [] (const char* name, float a, float su, float at, float st, float rg, float fo, float mix)
    { return FactoryPreset { name, { { "attack", a }, { "sustain", su }, { "atktime", at }, { "sustime", st }, { "range", rg }, { "focus", fo }, { "link", 100.0f }, { "mix", mix }, { "output", 0.0f } } }; };
    static const std::vector<FactoryPreset> presets {
        pr ("Init",                0,    0,   10, 300, 12, 0,   100),
        pr ("Punchy Kick",         60,  -20,  8,  250, 12, 0,   100),
        pr ("Snare Snap",          70,   0,   5,  200, 12, 150, 100),
        pr ("Tight Drums (Room -)", 20, -60,  10, 400, 12, 80,  100),
        pr ("Room Bloom",          0,    60,  10, 600, 9,  80,  100),
        pr ("Soften Attack",      -60,   0,   15, 300, 9,  0,   100),
        pr ("Guitar Pick",         40,  -10,  4,  200, 9,  200, 100),
        pr ("Master Punch (subtle)", 20, 0,   12, 300, 4,  100, 100),
        pr ("Parallel Smack",      100, -30,  6,  250, 18, 100, 40),
    };
    return presets;
}

void TransientShaperProcessor::applyFactoryPreset (int index)
{
    const auto& list = factoryPresets();
    if (index < 0 || index >= (int) list.size()) return;
    for (const auto& [id, value] : list[(size_t) index].values)
        if (auto* p = state.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
    if (auto* p = state.getParameter ("delta")) p->setValueNotifyingHost (0.0f);
}

void TransientShaperProcessor::getStateInformation (MemoryBlock& destData)
{
    auto s = state.copyState();
    s.setProperty ("formatVersion", 1, nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, destData);
}

void TransientShaperProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (state.state.getType()))
            state.replaceState (ValueTree::fromXml (*xml));
}

AudioProcessorEditor* TransientShaperProcessor::createEditor() { return new TransientShaperEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new TransientShaperProcessor(); }
