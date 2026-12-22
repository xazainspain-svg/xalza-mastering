#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;
namespace stq = xaza::stq;

namespace
{
template <size_t N> StringArray hzList (const double (&list)[N], const char* offText = nullptr)
{
    StringArray s;
    for (double f : list)
        s.add (f == 0.0 && offText != nullptr ? String (offText)
               : f >= 1000.0 ? String (f / 1000.0, f >= 10000.0 || std::fmod (f, 1000.0) == 0.0 ? (std::fmod (f, 1000.0) == 0.0 ? 0 : 1) : 2) + " kHz"
                             : String (f, std::fmod (f, 1.0) == 0.0 ? 0 : 1) + " Hz");
    return s;
}
template <size_t N> StringArray qList (const double (&list)[N]) { StringArray s; for (double q : list) s.add ("Q " + String (q, 2)); return s; }
}

const std::vector<const char*>& StepEqProcessor::setControls()
{
    static const std::vector<const char*> c { "Hpf", "LsFreq", "LsGain", "LsShape", "LowFreq", "LowGain", "LowQ", "MidFreq", "MidGain", "MidQ",
                                              "HighFreq", "HighGain", "HighQ", "HsFreq", "HsGain", "HsShape", "Lpf" };
    return c;
}

AudioProcessorValueTreeState::ParameterLayout StepEqProcessor::createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout l;
    const stq::Set d;
    for (int s = 0; s < 2; ++s)
    {
        const String n = s == 0 ? "A " : "B ";
        auto choice = [&] (const char* what, const char* name, StringArray items, int def)
        { l.add (std::make_unique<AudioParameterChoice> (ParameterID { setId (s, what), 1 }, n + name, items, def)); };
        auto gain = [&] (const char* what, const char* name)
        {
            l.add (std::make_unique<AudioParameterFloat> (ParameterID { setId (s, what), 1 }, n + name, NormalisableRange<float> (-16.0f, 16.0f, 0.5f), 0.0f,
                       AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction ([] (float v, int) { return (v > 0 ? "+" : "") + String (v, 1) + " dB"; })));
        };
        const StringArray shapes { "Soft", "Normal", "Firm" };
        choice ("Hpf", "High-pass", hzList (stq::hpfFreqs, "Off"), d.hpf);
        choice ("LsFreq", "Low Shelf Freq", hzList (stq::lowShelfFreqs), d.lsFreq);
        gain ("LsGain", "Low Shelf Gain");
        choice ("LsShape", "Low Shelf Shape", shapes, d.lsShape);
        choice ("LowFreq", "Low Freq", hzList (stq::lowFreqs), d.lowFreq);
        gain ("LowGain", "Low Gain");
        choice ("LowQ", "Low Q", qList (stq::bellQs), d.lowQ);
        choice ("MidFreq", "Mid Freq", hzList (stq::midFreqs), d.midFreq);
        gain ("MidGain", "Mid Gain");
        choice ("MidQ", "Mid Q", qList (stq::bellQs), d.midQ);
        choice ("HighFreq", "High Freq", hzList (stq::highFreqs), d.highFreq);
        gain ("HighGain", "High Gain");
        choice ("HighQ", "High Q", qList (stq::bellQs), d.highQ);
        choice ("HsFreq", "High Shelf Freq", hzList (stq::highShelfFreqs), d.hsFreq);
        gain ("HsGain", "High Shelf Gain");
        choice ("HsShape", "High Shelf Shape", shapes, d.hsShape);
        choice ("Lpf", "Low-pass", hzList (stq::lpfFreqs, "Off"), d.lpf);
    }
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "channels", 1 }, "Channels", StringArray { "Linked", "Dual L/R", "Mid/Side" }, 0));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "qlaw", 1 }, "Bell Q", StringArray { "Constant Q", "Proportional Q" }, 0));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "output", 1 }, "Output", NormalisableRange<float> (-12.0f, 12.0f, 0.5f), 0.0f,
               AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction ([] (float v, int) { return String (v, 1) + " dB"; })));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "bypass", 1 }, "Bypass", false));
    return l;
}

StepEqProcessor::StepEqProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "XazaStepEQ", createLayout())
{
    bypassParam = dynamic_cast<AudioParameterBool*> (state.getParameter ("bypass"));
}

bool StepEqProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo()) return false;
    return layouts.getMainInputChannelSet() == out;
}

stq::Params StepEqProcessor::readParams() const
{
    stq::Params p;
    for (int s = 0; s < 2; ++s)
    {
        auto v = [this, s] (const char* what) { return state.getRawParameterValue (setId (s, what))->load(); };
        auto i = [&] (const char* what) { return (int) std::lround (v (what)); };
        auto& d = p.sets[(size_t) s];
        d.hpf = i ("Hpf"); d.lsFreq = i ("LsFreq"); d.lsGain = v ("LsGain"); d.lsShape = i ("LsShape");
        d.lowFreq = i ("LowFreq"); d.lowGain = v ("LowGain"); d.lowQ = i ("LowQ");
        d.midFreq = i ("MidFreq"); d.midGain = v ("MidGain"); d.midQ = i ("MidQ");
        d.highFreq = i ("HighFreq"); d.highGain = v ("HighGain"); d.highQ = i ("HighQ");
        d.hsFreq = i ("HsFreq"); d.hsGain = v ("HsGain"); d.hsShape = i ("HsShape"); d.lpf = i ("Lpf");
    }
    p.channels = (stq::Channels) jlimit (0, 2, (int) state.getRawParameterValue ("channels")->load());
    p.qlaw = (stq::QLaw) jlimit (0, 1, (int) state.getRawParameterValue ("qlaw")->load());
    p.outputDb = state.getRawParameterValue ("output")->load();
    return p;
}

void StepEqProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, jmax (16, samplesPerBlock), jmax (1, getTotalNumOutputChannels()));
    engine.snapParams (readParams());
    setLatencySamples (0);
    bypassMix.prepare (sampleRate, 0.02, bypassParam->get() ? 1.0 : 0.0);
    for (auto& d : dryScratch) d.assign ((size_t) jmax (16, samplesPerBlock), 0.0f);
}

void StepEqProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    const xazaui::VisualTap::Block visualBlock (visualTap, buffer);
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples(), chans = jmin (2, buffer.getNumChannels());
    for (int c = getTotalNumInputChannels(); c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, n);
    if (n == 0) return;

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

const std::vector<StepEqProcessor::FactoryPreset>& StepEqProcessor::factoryPresets()
{
    // values are step indices into the lists of StepEqEngine.h (gains in dB)
    auto pr = [] (const char* name, float channels, float qlaw, std::vector<std::pair<const char*, float>> a, std::vector<std::pair<const char*, float>> b = {})
    {
        FactoryPreset fp { name, { { "channels", channels }, { "qlaw", qlaw }, { "output", 0.0f } } };
        const stq::Set d;
        const std::vector<std::pair<const char*, float>> defaults { { "Hpf", (float) d.hpf }, { "LsFreq", (float) d.lsFreq }, { "LsGain", 0 }, { "LsShape", (float) d.lsShape },
            { "LowFreq", (float) d.lowFreq }, { "LowGain", 0 }, { "LowQ", (float) d.lowQ }, { "MidFreq", (float) d.midFreq }, { "MidGain", 0 }, { "MidQ", (float) d.midQ },
            { "HighFreq", (float) d.highFreq }, { "HighGain", 0 }, { "HighQ", (float) d.highQ }, { "HsFreq", (float) d.hsFreq }, { "HsGain", 0 }, { "HsShape", (float) d.hsShape }, { "Lpf", (float) d.lpf } };
        for (int s = 0; s < 2; ++s)
            for (auto [what, v] : defaults)
            {
                for (const auto& [w, x] : (s == 0 ? a : b)) if (String (w) == what) v = x;
                fp.values.push_back ({ setId (s, what), v });
            }
        return fp;
    };
    static const std::vector<FactoryPreset> presets {
        pr ("Init", 0, 0, {}),
        pr ("Gentle Master Lift", 0, 0, { { "Hpf", 3 }, { "LowFreq", 6 }, { "LowGain", 1.0f }, { "LowQ", 1 }, { "HsFreq", 9 }, { "HsGain", 1.5f } }),
        pr ("Low Mid Clean-up", 0, 1, { { "MidFreq", 1 }, { "MidGain", -2.0f }, { "MidQ", 4 } }),
        pr ("Presence Air", 0, 0, { { "HighFreq", 5 }, { "HighGain", 1.0f }, { "HighQ", 2 }, { "HsFreq", 11 }, { "HsGain", 2.0f }, { "HsShape", 0 } }),
        pr ("Warm Bottom", 0, 0, { { "LsFreq", 7 }, { "LsGain", 1.5f }, { "LsShape", 0 }, { "MidFreq", 2 }, { "MidGain", -1.0f }, { "MidQ", 2 } }),
        pr ("M/S: Mono Low, Wide Air", 2, 0, { { "LowFreq", 5 }, { "LowGain", 0.5f } }, { { "Hpf", 10 }, { "HsFreq", 8 }, { "HsGain", 2.0f } }),
        pr ("Narrow Dip (Proportional)", 0, 1, { { "MidFreq", 9 }, { "MidGain", -4.0f }, { "MidQ", 5 } }),
        pr ("Rumble + Fizz Filter", 0, 0, { { "Hpf", 5 }, { "Lpf", 3 } }),
    };
    return presets;
}

void StepEqProcessor::applyFactoryPreset (int index)
{
    const auto& list = factoryPresets();
    if (index < 0 || index >= (int) list.size()) return;
    for (const auto& [id, value] : list[(size_t) index].values)
        if (auto* p = state.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void StepEqProcessor::getStateInformation (MemoryBlock& destData)
{
    auto s = state.copyState();
    s.setProperty ("formatVersion", 1, nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, destData);
}

void StepEqProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (state.state.getType()))
            state.replaceState (ValueTree::fromXml (*xml));
}

AudioProcessorEditor* StepEqProcessor::createEditor() { return new StepEqEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new StepEqProcessor(); }
