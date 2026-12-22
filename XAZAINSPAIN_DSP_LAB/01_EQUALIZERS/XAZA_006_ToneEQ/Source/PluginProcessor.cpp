#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;
using xaza::tne::Params; using xaza::tne::Shape; using xaza::tne::Style; using xaza::tne::Route; using xaza::tne::numBands;

namespace
{
const char* bandNames[numBands] = { "Low", "Low Mid", "High Mid", "High" };
const float defaultFreqs[numBands] = { 100.0f, 400.0f, 3000.0f, 10000.0f };
const float defaultWidths[numBands] = { 1.5f, 1.5f, 1.5f, 1.5f };
}

AudioProcessorValueTreeState::ParameterLayout ToneEqProcessor::createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout l;
    auto num = [] (const String& id, const String& name, NormalisableRange<float> r, float def, const String& unit, int decimals)
    {
        return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def,
                   AudioParameterFloatAttributes().withLabel (unit)
                       .withStringFromValueFunction ([unit, decimals] (float v, int) { return String (v, decimals) + (unit.isEmpty() ? "" : " " + unit); }));
    };
    for (int b = 0; b < numBands; ++b)
    {
        const String n = String (bandNames[b]) + " ";
        NormalisableRange<float> fr ((float) xaza::tne::bandMin[b], (float) xaza::tne::bandMax[b], 0.1f);
        fr.setSkewForCentre (std::sqrt ((float) (xaza::tne::bandMin[b] * xaza::tne::bandMax[b])));
        l.add (std::make_unique<AudioParameterBool> (ParameterID { bandId (b, "On"), 1 }, n + "On", true));
        l.add (num (bandId (b, "Gain"), n + "Gain", NormalisableRange<float> (-12.0f, 12.0f, 0.01f), 0.0f, "dB", 2));
        l.add (num (bandId (b, "Freq"), n + "Freq", fr, defaultFreqs[b], "Hz", 1));
        l.add (num (bandId (b, "Width"), n + "Width", NormalisableRange<float> (0.3f, 4.0f, 0.01f), defaultWidths[b], "oct", 2));
        l.add (std::make_unique<AudioParameterChoice> (ParameterID { bandId (b, "Style"), 1 }, n + "Style", styleNames(), 0));
        l.add (std::make_unique<AudioParameterChoice> (ParameterID { bandId (b, "Route"), 1 }, n + "Route", routeNames(), 0));
        if (b == 0 || b == numBands - 1)
            l.add (std::make_unique<AudioParameterChoice> (ParameterID { bandId (b, "Shape"), 1 }, n + "Shape", StringArray { "Bell", "Shelf" }, 1));
    }
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "autoGain", 1 }, "Auto Gain", true));
    l.add (num ("output", "Output", NormalisableRange<float> (-12.0f, 12.0f, 0.01f), 0.0f, "dB", 1));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "bypass", 1 }, "Bypass", false));
    return l;
}

ToneEqProcessor::ToneEqProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "XazaToneEQ", createLayout())
{
    bypassParam = dynamic_cast<AudioParameterBool*> (state.getParameter ("bypass"));
}

bool ToneEqProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo()) return false;
    return layouts.getMainInputChannelSet() == out;
}

Params ToneEqProcessor::readParams() const
{
    auto v = [this] (const String& id) { return state.getRawParameterValue (id)->load(); };
    Params p;
    for (int b = 0; b < numBands; ++b)
    {
        auto& d = p.bands[(size_t) b];
        d.on = v (bandId (b, "On")) > 0.5f;
        d.gainDb = v (bandId (b, "Gain"));
        d.freq = v (bandId (b, "Freq"));
        d.widthOct = v (bandId (b, "Width"));
        d.style = (Style) jlimit (0, 2, (int) v (bandId (b, "Style")));
        d.route = (Route) jlimit (0, 2, (int) v (bandId (b, "Route")));
        d.shape = (b == 0 || b == numBands - 1) && v (bandId (b, "Shape")) > 0.5f ? Shape::Shelf : Shape::Bell;
    }
    p.autoGain = v ("autoGain") > 0.5f;
    p.outputDb = v ("output");
    return p;
}

void ToneEqProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, jmax (16, samplesPerBlock), jmax (1, getTotalNumOutputChannels()));
    engine.snapParams (readParams());
    setLatencySamples (0);
    bypassMix.prepare (sampleRate, 0.02, bypassParam->get() ? 1.0 : 0.0);
    for (auto& d : dryScratch) d.assign ((size_t) jmax (16, samplesPerBlock), 0.0f);
}

void ToneEqProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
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

const std::vector<ToneEqProcessor::FactoryPreset>& ToneEqProcessor::factoryPresets()
{
    // per band: gain, freq, width (oct), style (0 Clean, 1 Broad, 2 Contour), route (0 Stereo, 1 Mid, 2 Side); Low / High shape: 0 Bell, 1 Shelf
    struct B { float gain, freq, width, style, route; };
    auto pr = [] (const char* name, std::array<B, numBands> bands, float lowShape = 1, float highShape = 1, float out = 0.0f)
    {
        FactoryPreset fp { name, { { "output", out }, { "autoGain", 1.0f }, { bandId (0, "Shape"), lowShape }, { bandId (numBands - 1, "Shape"), highShape } } };
        for (int b = 0; b < numBands; ++b)
        {
            const auto& d = bands[(size_t) b];
            for (auto [id, v] : std::initializer_list<std::pair<const char*, float>> { { "On", 1.0f }, { "Gain", d.gain }, { "Freq", d.freq }, { "Width", d.width },
                     { "Style", d.style }, { "Route", d.route } })
                fp.values.push_back ({ bandId (b, id), v });
        }
        return fp;
    };
    const B l0 { 0, 100, 1.5f, 0, 0 }, m1 { 0, 400, 1.5f, 0, 0 }, m2 { 0, 3000, 1.5f, 0, 0 }, h0 { 0, 10000, 1.5f, 0, 0 };
    static const std::vector<FactoryPreset> presets {
        pr ("Init", { l0, m1, m2, h0 }),
        pr ("Warm Glow", { B { 1.5f, 120, 1.5f, 1, 0 }, B { 0.8f, 350, 2.0f, 1, 0 }, B { -0.8f, 2800, 2.0f, 1, 0 }, B { 0.5f, 12000, 1.5f, 1, 0 } }),
        pr ("Open Top", { l0, m1, B { 0.8f, 4500, 2.5f, 1, 0 }, B { 2.0f, 11000, 1.5f, 1, 0 } }),
        pr ("Tight Low End", { B { 1.5f, 70, 1.5f, 2, 0 }, B { -1.5f, 250, 1.2f, 0, 0 }, m2, h0 }),
        pr ("Mid Focus", { l0, B { -1.0f, 300, 1.5f, 1, 1 }, B { 1.2f, 2200, 1.5f, 1, 1 }, h0 }),
        pr ("Wide Air (Side)", { l0, m1, m2, B { 2.5f, 9000, 1.5f, 1, 2 } }),
        pr ("De-Box", { l0, B { -2.0f, 450, 1.0f, 0, 0 }, m2, h0 }),
        pr ("Smile (Contour)", { B { 2.0f, 90, 1.5f, 2, 0 }, B { -1.0f, 600, 2.5f, 1, 0 }, m2, B { 2.0f, 10000, 1.5f, 2, 0 } }),
    };
    return presets;
}

void ToneEqProcessor::applyFactoryPreset (int index)
{
    const auto& list = factoryPresets();
    if (index < 0 || index >= (int) list.size()) return;
    for (const auto& [id, value] : list[(size_t) index].values)
        if (auto* p = state.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void ToneEqProcessor::getStateInformation (MemoryBlock& destData)
{
    auto s = state.copyState();
    s.setProperty ("formatVersion", 1, nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, destData);
}

void ToneEqProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (state.state.getType()))
            state.replaceState (ValueTree::fromXml (*xml));
}

AudioProcessorEditor* ToneEqProcessor::createEditor() { return new ToneEqEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ToneEqProcessor(); }
