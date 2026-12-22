#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;
using namespace xaza::deess;

AudioProcessorValueTreeState::ParameterLayout DeEsserProcessor::createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout l;
    auto num = [] (const String& id, const String& name, float lo, float hi, float def, const char* unit, int decimals, float centre = 0.0f)
    {
        NormalisableRange<float> r (lo, hi, 0.01f);
        if (centre > 0.0f) r.setSkewForCentre (centre);
        const String u (unit);
        return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def,
                                                      AudioParameterFloatAttributes().withLabel (u)
                                                          .withStringFromValueFunction ([u, decimals] (float v, int) { return String (v, decimals) + (u.isEmpty() ? "" : " " + u); }));
    };
    l.add (num ("freq", "Frequency", 2000.0f, 16000.0f, 6500.0f, "Hz", 0, 6000.0f));
    l.add (num ("width", "Width (Q)", 0.5f, 4.0f, 1.0f, "", 2, 1.0f));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "detect", 1 }, "Detection", StringArray { "Absolute", "Relative" }, 1));
    l.add (num ("threshold", "Threshold", -60.0f, 0.0f, -12.0f, "dB", 1));
    l.add (num ("ratio", "Ratio", 1.5f, 20.0f, 4.0f, ":1", 1, 4.0f));
    l.add (num ("range", "Range", 0.0f, 24.0f, 8.0f, "dB", 1));
    l.add (num ("release", "Release", 10.0f, 300.0f, 60.0f, "ms", 0, 60.0f));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "mode", 1 }, "Mode", StringArray { "Split", "Wide", "Shelf" }, 0));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "lookahead", 1 }, "Lookahead", false));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "listen", 1 }, "Listen", false));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "delta", 1 }, "Delta", false));
    l.add (num ("output", "Output", -24.0f, 12.0f, 0.0f, "dB", 1));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "bypass", 1 }, "Bypass", false));
    return l;
}

DeEsserProcessor::DeEsserProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "XazaDeEsser", createLayout())
{
    bypassParam = dynamic_cast<AudioParameterBool*> (state.getParameter ("bypass"));
    setLatencySamples (0);   // lookahead off by default
}

bool DeEsserProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo()) return false;
    return layouts.getMainInputChannelSet() == out;
}

Params DeEsserProcessor::readParams() const
{
    auto v = [this] (const String& id) { return state.getRawParameterValue (id)->load(); };
    Params p;
    p.freqHz = v ("freq");
    p.widthQ = v ("width");
    p.detect = (Detect) jlimit (0, 1, (int) v ("detect"));
    p.thresholdDb = p.detect == Detect::Relative ? jmax (-30.0f, v ("threshold")) : v ("threshold");
    p.ratio = v ("ratio");
    p.rangeDb = v ("range");
    p.releaseMs = v ("release");
    p.mode = (Mode) jlimit (0, 2, (int) v ("mode"));
    p.lookahead = v ("lookahead") > 0.5f;
    p.listen = v ("listen") > 0.5f;
    p.delta = v ("delta") > 0.5f;
    p.outputDb = v ("output");
    return p;
}

void DeEsserProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    const int chans = jmax (1, getTotalNumOutputChannels());
    engine.prepare (sampleRate, chans);
    engine.snapParams (readParams());
    setLatencySamples (engine.latency());
    bypassDelay.prepare (chans, Engine::lookaheadFor (sampleRate));
    bypassDelay.setDelay (engine.latency());
    bypassMix.prepare (sampleRate, 0.02, bypassParam->get() ? 1.0 : 0.0);
    for (auto& d : dryScratch) d.assign ((size_t) jmax (16, samplesPerBlock), 0.0f);
}

void DeEsserProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    const xazaui::VisualTap::Block visualBlock (visualTap, buffer);
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples(), chans = jmin (2, buffer.getNumChannels());
    for (int c = getTotalNumInputChannels(); c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, n);
    if (n == 0) return;

    bypassMix.setTarget (bypassParam->get() ? 1.0 : 0.0);
    const bool bypassActive = bypassMix.isSmoothing() || bypassMix.getCurrent() > 0.0;

    engine.setParams (readParams());
    if (engine.latency() != getLatencySamples())   // Lookahead switched: report the new latency to the host
    {
        setLatencySamples (engine.latency());
        bypassDelay.setDelay (engine.latency());
    }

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

const std::vector<DeEsserProcessor::FactoryPreset>& DeEsserProcessor::factoryPresets()
{
    // freq, width Q, detect (0 abs / 1 rel), threshold, ratio, range, release ms, mode (0 split / 1 wide / 2 shelf), lookahead
    auto pr = [] (const char* name, float f, float q, float det, float th, float ra, float rg, float re, float mo, float la)
    { return FactoryPreset { name, { { "freq", f }, { "width", q }, { "detect", det }, { "threshold", th }, { "ratio", ra }, { "range", rg }, { "release", re },
                                     { "mode", mo }, { "lookahead", la }, { "listen", 0.0f }, { "delta", 0.0f }, { "output", 0.0f } } }; };
    static const std::vector<FactoryPreset> presets {
        pr ("Init",                  6500, 1.0f, 1, -12, 4,  8,  60, 0, 0),
        pr ("Vocal Classic",         6500, 1.0f, 1, -14, 4,  6,  60, 0, 1),
        pr ("Bright Female",         8000, 1.2f, 1, -14, 5,  8,  50, 0, 1),
        pr ("Male Low Esses",        4800, 1.0f, 1, -12, 4,  6,  60, 0, 1),
        pr ("Hard Sibilance",        6000, 0.8f, 1, -18, 8,  12, 40, 0, 1),
        pr ("Gentle Shelf (Bus)",    7000, 1.0f, 1, -10, 3,  4,  80, 2, 0),
        pr ("Broadband Duck",        5500, 1.0f, 1, -12, 4,  5,  60, 1, 1),
        pr ("Cymbal Tamer",          9000, 0.7f, 0, -24, 3,  6,  100, 2, 0),
        pr ("Absolute -30 dB",       6500, 1.0f, 0, -30, 4,  8,  60, 0, 0),
    };
    return presets;
}

void DeEsserProcessor::applyFactoryPreset (int index)
{
    const auto& list = factoryPresets();
    if (index < 0 || index >= (int) list.size()) return;
    for (const auto& [id, value] : list[(size_t) index].values)
        if (auto* p = state.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void DeEsserProcessor::getStateInformation (MemoryBlock& destData)
{
    auto s = state.copyState();
    s.setProperty ("formatVersion", 1, nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, destData);
}

void DeEsserProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (state.state.getType()))
            state.replaceState (ValueTree::fromXml (*xml));
}

AudioProcessorEditor* DeEsserProcessor::createEditor() { return new DeEsserEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new DeEsserProcessor(); }
