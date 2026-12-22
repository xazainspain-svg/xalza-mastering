#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;
using xaza::hgn::Params;

AudioProcessorValueTreeState::ParameterLayout HarmonicGeneratorProcessor::createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout l;
    auto num = [] (const String& id, const String& name, NormalisableRange<float> r, float def, const String& unit, int decimals)
    {
        return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def,
                   AudioParameterFloatAttributes().withLabel (unit)
                       .withStringFromValueFunction ([unit, decimals] (float v, int) { return String (v, decimals) + (unit.isEmpty() ? "" : " " + unit); }));
    };
    l.add (num ("drive", "Drive", NormalisableRange<float> (-12.0f, 24.0f, 0.01f), 0.0f, "dB", 1));
    const char* hn[] = { "H2", "H3", "H4", "H5" };
    const float hdef[] = { -30.0f, -40.0f, -60.0f, -70.0f };
    for (int h = 0; h < xaza::hgn::numHarmonics; ++h)
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { String ("h") + String (h + 2), 1 }, String (hn[h]) + " Level",
                   NormalisableRange<float> (-96.0f, -6.0f, 0.1f), hdef[h],
                   AudioParameterFloatAttributes().withLabel ("dBc").withStringFromValueFunction ([] (float v, int) { return v <= -95.9f ? String ("off") : String (v, 1) + " dBc"; })));
    NormalisableRange<float> lo (20.0f, 2000.0f, 0.1f); lo.setSkewForCentre (200.0f);
    NormalisableRange<float> hi (200.0f, 20000.0f, 1.0f); hi.setSkewForCentre (3000.0f);
    l.add (num ("focusLow", "Focus Low", lo, 20.0f, "Hz", 0));
    l.add (num ("focusHigh", "Focus High", hi, 20000.0f, "Hz", 0));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "route", 1 }, "Route", StringArray { "Stereo", "Mid", "Side" }, 0));
    l.add (num ("mix", "Mix", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f, "%", 0));
    l.add (num ("output", "Output", NormalisableRange<float> (-12.0f, 12.0f, 0.01f), 0.0f, "dB", 1));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "bypass", 1 }, "Bypass", false));
    return l;
}

HarmonicGeneratorProcessor::HarmonicGeneratorProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "XazaHarmonicGenerator", createLayout())
{
    bypassParam = dynamic_cast<AudioParameterBool*> (state.getParameter ("bypass"));
}

bool HarmonicGeneratorProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo()) return false;
    return layouts.getMainInputChannelSet() == out;
}

Params HarmonicGeneratorProcessor::readParams() const
{
    auto v = [this] (const String& id) { return state.getRawParameterValue (id)->load(); };
    Params p;
    p.driveDb = v ("drive");
    for (int h = 0; h < xaza::hgn::numHarmonics; ++h) p.levelDb[(size_t) h] = v ("h" + String (h + 2));
    p.focusLowHz = v ("focusLow"); p.focusHighHz = v ("focusHigh");
    p.route = (xaza::hgn::Route) jlimit (0, 2, (int) v ("route"));
    p.mix = v ("mix") / 100.0;
    p.outputDb = v ("output");
    return p;
}

void HarmonicGeneratorProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, jmax (16, samplesPerBlock), jmax (1, getTotalNumOutputChannels()));
    engine.snapParams (readParams());
    setLatencySamples (engine.latency());
    bypassDelay.prepare (2, engine.latency()); bypassDelay.setDelay (engine.latency());
    bypassMix.prepare (sampleRate, 0.02, bypassParam->get() ? 1.0 : 0.0);
    for (auto& d : dryScratch) d.assign ((size_t) jmax (16, samplesPerBlock), 0.0f);
}

void HarmonicGeneratorProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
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

const std::vector<HarmonicGeneratorProcessor::FactoryPreset>& HarmonicGeneratorProcessor::factoryPresets()
{
    // drive dB, H2..H5 dBc (-96 = off), focus low Hz, focus high Hz, route, mix %
    struct P { const char* name; float drive, h[4], fl, fh, route, mix; };
    static const P list[] = {
        { "Init",                 0, { -30, -40, -60, -70 },  20, 20000, 0, 100 },
        { "Warm Even",            0, { -24, -96, -45, -96 },  20, 20000, 0, 100 },
        { "Gentle Odd Edge",      0, { -96, -30, -96, -50 },  20, 20000, 0, 100 },
        { "Bass Weight (Focus)",  6, { -20, -32, -50, -60 },  20, 250,   0, 100 },
        { "Presence Sheen",       0, { -28, -40, -96, -96 },  2000, 20000, 0, 60 },
        { "Mid Density",          3, { -26, -34, -55, -65 },  80, 12000, 1, 100 },
        { "Side Air",             0, { -30, -96, -50, -96 },  4000, 20000, 2, 80 },
        { "Master Glow",          0, { -34, -42, -62, -72 },  30, 18000, 0, 100 },
    };
    static const std::vector<FactoryPreset> presets = []
    {
        std::vector<FactoryPreset> v;
        for (const auto& p : list)
        {
            FactoryPreset f { p.name, { { "drive", p.drive }, { "focusLow", p.fl }, { "focusHigh", p.fh }, { "route", p.route }, { "mix", p.mix }, { "output", 0.0f } } };
            for (int h = 0; h < 4; ++h) f.values.push_back ({ "h" + String (h + 2), p.h[h] });
            v.push_back (f);
        }
        return v;
    }();
    return presets;
}

void HarmonicGeneratorProcessor::applyFactoryPreset (int index)
{
    const auto& list = factoryPresets();
    if (index < 0 || index >= (int) list.size()) return;
    for (const auto& [id, value] : list[(size_t) index].values)
        if (auto* p = state.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void HarmonicGeneratorProcessor::getStateInformation (MemoryBlock& destData)
{
    auto s = state.copyState();
    s.setProperty ("formatVersion", 1, nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, destData);
}

void HarmonicGeneratorProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (state.state.getType()))
            state.replaceState (ValueTree::fromXml (*xml));
}

AudioProcessorEditor* HarmonicGeneratorProcessor::createEditor() { return new HarmonicGeneratorEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new HarmonicGeneratorProcessor(); }
