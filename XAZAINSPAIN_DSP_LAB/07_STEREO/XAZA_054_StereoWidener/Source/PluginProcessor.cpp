#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;

AudioProcessorValueTreeState::ParameterLayout StereoWidenerProcessor::createLayout()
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
    auto flag = [] (const char* id, const char* name) { return std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, false); };
    l.add (num ("amount", "Amount", 0.0f, 100.0f, 50.0f, "%", 0));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "mode", 1 }, "Mode", StringArray { "Haas", "Diffuse" }, 1));
    l.add (num ("delay", "Haas Delay", 3.0f, 30.0f, 12.0f, "ms", 1));
    l.add (num ("size", "Diffuse Size", 50.0f, 200.0f, 100.0f, "%", 0));
    l.add (num ("lowcut", "Low Cut", 20.0f, 1000.0f, 300.0f, "Hz", 0, 200.0f));
    l.add (num ("highcut", "High Cut", 2000.0f, 20000.0f, 16000.0f, "Hz", 0, 8000.0f));
    l.add (num ("width", "Width (existing side)", 0.0f, 200.0f, 100.0f, "%", 0));
    l.add (num ("output", "Output", -24.0f, 12.0f, 0.0f, "dB", 1));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "bypass", 1 }, "Bypass", false));
    return l;
}

StereoWidenerProcessor::StereoWidenerProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "XazaStereoWidener", createLayout())
{
    bypassParam = dynamic_cast<AudioParameterBool*> (state.getParameter ("bypass"));
}

bool StereoWidenerProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo()) return false;
    return layouts.getMainInputChannelSet() == out;
}

xaza::wide::Params StereoWidenerProcessor::readParams() const
{
    auto v = [this] (const char* id) { return state.getRawParameterValue (id)->load(); };
    xaza::wide::Params p;
    p.amount = v ("amount") * 0.01;
    p.mode = (xaza::wide::Mode) jlimit (0, 1, (int) v ("mode"));
    p.delayMs = v ("delay");
    p.size = v ("size") * 0.01;
    p.lowCutHz = v ("lowcut");
    p.highCutHz = v ("highcut");
    p.width = v ("width") * 0.01;
    p.outputDb = v ("output");
    return p;
}

void StereoWidenerProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, jmax (1, getTotalNumOutputChannels()));
    engine.snapParams (readParams());
    setLatencySamples (0);
    bypassMix.prepare (sampleRate, 0.02, bypassParam->get() ? 1.0 : 0.0);
    for (auto& d : dryScratch) d.assign ((size_t) jmax (16, samplesPerBlock), 0.0f);
}

void StereoWidenerProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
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

const std::vector<StereoWidenerProcessor::FactoryPreset>& StereoWidenerProcessor::factoryPresets()
{
    // amount %, mode (0 Haas / 1 Diffuse), delay ms, size %, low cut Hz, high cut Hz, width %
    auto pr = [] (const char* name, float am, float mo, float de, float sz, float lc, float hc, float wd)
    { return FactoryPreset { name, { { "amount", am }, { "mode", mo }, { "delay", de }, { "size", sz }, { "lowcut", lc }, { "highcut", hc }, { "width", wd }, { "output", 0.0f } } }; };
    static const std::vector<FactoryPreset> presets {
        pr ("Init",                       50,  1, 12, 100, 300, 16000, 100),
        pr ("Subtle Diffuse",             25,  1, 12, 100, 400, 14000, 100),
        pr ("Wide Diffuse",               80,  1, 12, 140, 250, 18000, 100),
        pr ("Haas Classic 12 ms",         60,  0, 12, 100, 300, 16000, 100),
        pr ("Haas Short 5 ms",            50,  0, 5,  100, 500, 16000, 100),
        pr ("Mono Synth to Stereo",       90,  1, 12, 160, 200, 18000, 100),
        pr ("Vocal Double Feel",          35,  0, 18, 100, 600, 12000, 100),
        pr ("Keep Low End Mono",          60,  1, 12, 100, 500, 16000, 70),
        pr ("Narrow (Width 50 %)",        0,   1, 12, 100, 300, 16000, 50),
    };
    return presets;
}

void StereoWidenerProcessor::applyFactoryPreset (int index)
{
    const auto& list = factoryPresets();
    if (index < 0 || index >= (int) list.size()) return;
    for (const auto& [id, value] : list[(size_t) index].values)
        if (auto* p = state.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void StereoWidenerProcessor::getStateInformation (MemoryBlock& destData)
{
    auto s = state.copyState();
    s.setProperty ("formatVersion", 1, nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, destData);
}

void StereoWidenerProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (state.state.getType()))
            state.replaceState (ValueTree::fromXml (*xml));
}

AudioProcessorEditor* StereoWidenerProcessor::createEditor() { return new StereoWidenerEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new StereoWidenerProcessor(); }
