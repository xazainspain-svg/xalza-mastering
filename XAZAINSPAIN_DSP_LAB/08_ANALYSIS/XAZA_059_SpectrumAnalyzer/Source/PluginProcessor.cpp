#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;

AudioProcessorValueTreeState::ParameterLayout SpectrumAnalyzerProcessor::createLayout()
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
    l.add (choice ("fft", "FFT Size", { "4096", "8192", "16384", "32768" }, 1));
    l.add (num ("average", "Average", 0.0f, 3000.0f, 300.0f, "ms", 0, 300.0f));
    l.add (choice ("smoothing", "Smoothing", { "Off", "1/24 oct", "1/12 oct", "1/6 oct", "1/3 oct", "1 oct" }, 2));
    l.add (num ("slope", "Slope", 0.0f, 6.0f, 4.5f, "dB/oct", 1));
    l.add (choice ("channel", "Channel", { "Mid", "Side", "Left", "Right", "Max L/R" }, 0));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "peakhold", 1 }, "Peak Hold", true));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "longterm", 1 }, "Long-Term Curve", false));
    l.add (choice ("range", "Range", { "60 dB", "90 dB", "120 dB" }, 1));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "bypass", 1 }, "Bypass", false));
    return l;
}

SpectrumAnalyzerProcessor::SpectrumAnalyzerProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "XazaSpectrumAnalyzer", createLayout())
{
    bypassParam = dynamic_cast<AudioParameterBool*> (state.getParameter ("bypass"));
}

bool SpectrumAnalyzerProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo()) return false;
    return layouts.getMainInputChannelSet() == out;
}

void SpectrumAnalyzerProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, jmax (1, getTotalNumOutputChannels()));
    setLatencySamples (0);
    bypassMix.prepare (sampleRate, 0.02, bypassParam->get() ? 1.0 : 0.0);
    for (auto& d : dryScratch) d.assign ((size_t) jmax (16, samplesPerBlock), 0.0f);
}

void SpectrumAnalyzerProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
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

const std::vector<SpectrumAnalyzerProcessor::FactoryPreset>& SpectrumAnalyzerProcessor::factoryPresets()
{
    // fft (index), average ms, smoothing (index), slope dB/oct, channel (index), peak hold, long-term, range (index)
    auto pr = [] (const char* name, float fft, float av, float sm, float sl, float ch, float ph, float lt, float rg)
    { return FactoryPreset { name, { { "fft", fft }, { "average", av }, { "smoothing", sm }, { "slope", sl }, { "channel", ch }, { "peakhold", ph }, { "longterm", lt }, { "range", rg } } }; };
    static const std::vector<FactoryPreset> presets {
        pr ("Init",                          1, 300,  2, 4.5f, 0, 1, 0, 1),
        pr ("Mix Overview (1/6 oct)",        1, 600,  3, 4.5f, 0, 1, 1, 1),
        pr ("Fine Resolution (32k, raw)",    3, 300,  0, 0.0f, 0, 1, 0, 2),
        pr ("Fast Response",                 0, 80,   1, 4.5f, 0, 0, 0, 1),
        pr ("Side Channel Check",            1, 500,  3, 4.5f, 1, 1, 1, 1),
        pr ("Pink Reference (3 dB/oct)",     1, 1000, 4, 3.0f, 0, 0, 1, 0),
        pr ("Flat Reading (0 dB/oct)",       1, 300,  2, 0.0f, 0, 1, 0, 2),
        pr ("Low End Detail",                3, 800,  2, 4.5f, 0, 1, 0, 1),
    };
    return presets;
}

void SpectrumAnalyzerProcessor::applyFactoryPreset (int index)
{
    const auto& list = factoryPresets();
    if (index < 0 || index >= (int) list.size()) return;
    for (const auto& [id, value] : list[(size_t) index].values)
        if (auto* p = state.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void SpectrumAnalyzerProcessor::getStateInformation (MemoryBlock& destData)
{
    auto s = state.copyState();
    s.setProperty ("formatVersion", 1, nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, destData);
}

void SpectrumAnalyzerProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (state.state.getType()))
            state.replaceState (ValueTree::fromXml (*xml));
}

AudioProcessorEditor* SpectrumAnalyzerProcessor::createEditor() { return new SpectrumAnalyzerEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new SpectrumAnalyzerProcessor(); }
