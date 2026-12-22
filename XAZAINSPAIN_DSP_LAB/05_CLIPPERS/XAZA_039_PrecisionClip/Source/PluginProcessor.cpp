#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;

namespace ids
{
    static const char* input = "input";   static const char* ceiling = "ceiling"; static const char* curve = "curve";
    static const char* knee = "knee";     static const char* asym = "asym";       static const char* os = "os";
    static const char* adaa = "adaa";     static const char* output = "output";   static const char* mix = "mix";
    static const char* delta = "delta";   static const char* match = "match";     static const char* stereo = "stereo";
    static const char* guard = "guard";   static const char* bypass = "bypass";
}

AudioProcessorValueTreeState::ParameterLayout PrecisionClipProcessor::createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout l;
    auto db = [] (const char* id, const char* name, float lo, float hi, float def)
    {
        return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (lo, hi, 0.01f), def,
                                                      AudioParameterFloatAttributes().withLabel ("dB")
                                                          .withStringFromValueFunction ([] (float v, int) { return String (v, 2) + " dB"; }));
    };
    auto pct = [] (const char* id, const char* name, float def)
    {
        return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (0.0f, 100.0f, 0.1f), def,
                                                      AudioParameterFloatAttributes().withLabel ("%")
                                                          .withStringFromValueFunction ([] (float v, int) { return String (v, 1) + " %"; }));
    };
    l.add (db (ids::input, "Input", -12.0f, 24.0f, 0.0f));
    l.add (db (ids::ceiling, "Ceiling", -12.0f, 0.0f, -0.3f));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { ids::curve, 1 }, "Curve", StringArray { "Hard", "Knee", "Cubic", "Tanh", "Sigmoid" }, 1));
    l.add (pct (ids::knee, "Knee", 25.0f));
    l.add (pct (ids::asym, "Asymmetry", 0.0f));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { ids::os, 1 }, "Oversampling", StringArray { "1x", "2x", "4x", "8x", "16x" }, 3));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { ids::adaa, 1 }, "ADAA", true));
    l.add (db (ids::output, "Output", -24.0f, 12.0f, 0.0f));
    l.add (pct (ids::mix, "Mix", 100.0f));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { ids::delta, 1 }, "Delta", false));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { ids::match, 1 }, "Gain Match", false));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { ids::stereo, 1 }, "Stereo", StringArray { "L/R", "M/S" }, 0));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { ids::guard, 1 }, "TP Guard", true));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { ids::bypass, 1 }, "Bypass", false));
    return l;
}

PrecisionClipProcessor::PrecisionClipProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "XazaPrecisionClip", createLayout())
{
    bypassParam = dynamic_cast<AudioParameterBool*> (state.getParameter (ids::bypass));
    for (auto& h : history) h.store (0.0f);
}

bool PrecisionClipProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo()) return false;
    return layouts.getMainInputChannelSet() == out;
}

xaza::clip::Params PrecisionClipProcessor::readParams() const
{
    auto v = [this] (const char* id) { return state.getRawParameterValue (id)->load(); };
    xaza::clip::Params p;
    p.inputDb = v (ids::input);
    p.ceilingDb = v (ids::ceiling);
    p.curve = (xaza::dsp::Curve) (int) v (ids::curve);
    p.knee = v (ids::knee) * 0.01;
    p.asymmetry = v (ids::asym) * 0.01;
    p.oversamplingIndex = (int) v (ids::os);
    p.adaa = v (ids::adaa) > 0.5f;
    p.outputDb = v (ids::output);
    p.mix = v (ids::mix) * 0.01;
    p.delta = v (ids::delta) > 0.5f;
    p.gainMatch = v (ids::match) > 0.5f;
    p.stereo = v (ids::stereo) > 0.5f ? xaza::clip::StereoMode::MidSide : xaza::clip::StereoMode::LeftRight;
    p.guard = v (ids::guard) > 0.5f;
    return p;
}

void PrecisionClipProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    const int chans = jmax (1, getTotalNumOutputChannels());
    engine.prepare (sampleRate, jmax (16, samplesPerBlock), chans);
    engine.snapParams (readParams());
    setLatencySamples (engine.latency());
    bypassDelay.prepare (chans, engine.latency());
    bypassDelay.setDelay (engine.latency());
    bypassMix.prepare (sampleRate, 0.02, bypassParam->get() ? 1.0 : 0.0);
    for (auto& d : dryScratch) d.assign ((size_t) jmax (16, samplesPerBlock), 0.0f);
    historyInterval = jmax (64, (int) (sampleRate / 60.0));
}

void PrecisionClipProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    const xazaui::VisualTap::Block visualBlock (visualTap, buffer);
    ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples(), chans = jmin (2, buffer.getNumChannels());
    for (int c = getTotalNumInputChannels(); c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, n);
    if (n == 0) return;

    bypassMix.setTarget (bypassParam->get() ? 1.0 : 0.0);
    const bool bypassActive = bypassMix.isSmoothing() || bypassMix.getCurrent() > 0.0;

    // latency-compensated dry copy for bypass (host-side bypass then keeps the timeline aligned)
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

    // clip-depth history (~60 points per second)
    historyAccum = jmin (historyAccum, meters().clipDepthDb.load());
    historyCount += n;
    if (historyCount >= historyInterval)
    {
        const int w = historyWrite.load (std::memory_order_relaxed);
        history[(size_t) w].store (historyAccum, std::memory_order_relaxed);
        historyWrite.store ((w + 1) % historySize, std::memory_order_release);
        historyAccum = 0.0f;
        historyCount = 0;
    }
}

double PrecisionClipProcessor::transferCurve (double x) const
{
    const auto p = readParams();
    const double T = xaza::dsp::dbToGain (p.ceilingDb);
    xaza::dsp::Shaper s { p.curve, std::clamp (p.knee, 0.01, 0.99) };
    const double v = x / T;
    double y = s.f (v);
    if (v < 0.0 && p.asymmetry > 0.0) y = (1.0 - p.asymmetry) * y + p.asymmetry * xaza::dsp::Shaper { xaza::dsp::Curve::Sigmoid }.f (v);
    return T * y;
}

const std::vector<PrecisionClipProcessor::FactoryPreset>& PrecisionClipProcessor::factoryPresets()
{
    static const std::vector<FactoryPreset> presets {
        { "Init",               { { "input", 0.0f }, { "ceiling", -0.3f }, { "curve", 1.0f }, { "knee", 25.0f }, { "asym", 0.0f }, { "os", 3.0f }, { "mix", 100.0f }, { "output", 0.0f } } },
        { "Transparent Master", { { "input", 2.0f }, { "ceiling", -1.0f }, { "curve", 1.0f }, { "knee", 35.0f }, { "asym", 0.0f }, { "os", 4.0f }, { "mix", 100.0f }, { "output", 0.0f } } },
        { "Loud Master -1 dBTP",{ { "input", 5.0f }, { "ceiling", -1.0f }, { "curve", 1.0f }, { "knee", 20.0f }, { "asym", 0.0f }, { "os", 4.0f }, { "mix", 100.0f }, { "output", 0.0f } } },
        { "Hard Drum Bus",      { { "input", 8.0f }, { "ceiling", -0.5f }, { "curve", 0.0f }, { "knee", 0.0f }, { "asym", 0.0f }, { "os", 3.0f }, { "mix", 100.0f }, { "output", 0.0f } } },
        { "Warm Asymmetric",    { { "input", 6.0f }, { "ceiling", -1.0f }, { "curve", 3.0f }, { "knee", 25.0f }, { "asym", 40.0f }, { "os", 3.0f }, { "mix", 100.0f }, { "output", 0.0f } } },
        { "Soft Sigmoid Glue",  { { "input", 4.0f }, { "ceiling", -1.0f }, { "curve", 4.0f }, { "knee", 25.0f }, { "asym", 0.0f }, { "os", 3.0f }, { "mix", 100.0f }, { "output", 0.0f } } },
        { "Parallel Crunch",    { { "input", 12.0f }, { "ceiling", -3.0f }, { "curve", 2.0f }, { "knee", 25.0f }, { "asym", 15.0f }, { "os", 3.0f }, { "mix", 35.0f }, { "output", 0.0f } } },
        { "808 Control",        { { "input", 6.0f }, { "ceiling", -1.0f }, { "curve", 2.0f }, { "knee", 25.0f }, { "asym", 0.0f }, { "os", 4.0f }, { "mix", 100.0f }, { "output", 0.0f } } },
    };
    return presets;
}

void PrecisionClipProcessor::applyFactoryPreset (int index)
{
    const auto& list = factoryPresets();
    if (index < 0 || index >= (int) list.size()) return;
    for (const auto& [id, value] : list[(size_t) index].values)
        if (auto* p = state.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void PrecisionClipProcessor::getStateInformation (MemoryBlock& destData)
{
    auto s = state.copyState();
    s.setProperty ("formatVersion", 1, nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, destData);
}

void PrecisionClipProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (state.state.getType()))
            state.replaceState (ValueTree::fromXml (*xml));
}

AudioProcessorEditor* PrecisionClipProcessor::createEditor() { return new PrecisionClipEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new PrecisionClipProcessor(); }
