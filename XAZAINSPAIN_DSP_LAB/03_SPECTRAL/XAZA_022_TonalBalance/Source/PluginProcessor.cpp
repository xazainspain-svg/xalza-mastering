#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;
using namespace xaza::tonal;

AudioProcessorValueTreeState::ParameterLayout TonalBalanceProcessor::createLayout()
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
    l.add (num ("amount", "Amount", 0.0f, 100.0f, 50.0f, "%", 0));
    l.add (num ("tilt", "Target Tilt", -6.0f, 3.0f, -3.0f, "dB/oct", 1));
    l.add (num ("boost", "Max Boost", 0.0f, 12.0f, 4.0f, "dB", 1));
    l.add (num ("cut", "Max Cut", 0.0f, 12.0f, 6.0f, "dB", 1));
    l.add (num ("speed", "Speed", 0.2f, 20.0f, 3.0f, "s", 1, 3.0f));
    l.add (num ("resolution", "Resolution", 0.33f, 3.0f, 1.0f, "oct", 2, 1.0f));
    l.add (num ("low", "Low", 20.0f, 1000.0f, 30.0f, "Hz", 0, 100.0f));
    l.add (num ("high", "High", 2000.0f, 20000.0f, 18000.0f, "Hz", 0, 8000.0f));
    l.add (num ("gate", "Gate", -80.0f, -20.0f, -50.0f, "dBFS", 0));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "hold", 1 }, "Hold", false));
    l.add (num ("mix", "Mix", 0.0f, 100.0f, 100.0f, "%", 0));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "delta", 1 }, "Delta", false));
    l.add (num ("output", "Output", -24.0f, 12.0f, 0.0f, "dB", 1));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "bypass", 1 }, "Bypass", false));
    return l;
}

TonalBalanceProcessor::TonalBalanceProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "XazaTonalBalance", createLayout())
{
    bypassParam = dynamic_cast<AudioParameterBool*> (state.getParameter ("bypass"));
    setLatencySamples (Engine::fftSizeFor (48000.0));   // until prepareToPlay gives the real rate
}

bool TonalBalanceProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo()) return false;
    return layouts.getMainInputChannelSet() == out;
}

Params TonalBalanceProcessor::readParams() const
{
    auto v = [this] (const String& id) { return state.getRawParameterValue (id)->load(); };
    Params p;
    p.amount = v ("amount") * 0.01;
    p.tiltDbOct = v ("tilt");
    p.maxBoostDb = v ("boost");
    p.maxCutDb = v ("cut");
    p.speedSec = v ("speed");
    p.resolutionOct = v ("resolution");
    p.lowHz = v ("low");
    p.highHz = v ("high");
    p.gateDb = v ("gate");
    p.hold = v ("hold") > 0.5f;
    p.mix = v ("mix") * 0.01;
    p.delta = v ("delta") > 0.5f;
    p.outputDb = v ("output");
    return p;
}

void TonalBalanceProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    const int chans = jmax (1, getTotalNumOutputChannels());
    engine.prepare (sampleRate, chans);
    engine.snapParams (readParams());
    setLatencySamples (engine.latency());
    bypassDelay.prepare (chans, engine.latency());
    bypassDelay.setDelay (engine.latency());
    bypassMix.prepare (sampleRate, 0.02, bypassParam->get() ? 1.0 : 0.0);
    for (auto& d : dryScratch) d.assign ((size_t) jmax (16, samplesPerBlock), 0.0f);
}

void TonalBalanceProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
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

const std::vector<TonalBalanceProcessor::FactoryPreset>& TonalBalanceProcessor::factoryPresets()
{
    // amount %, tilt dB/oct, max boost, max cut, speed s, resolution oct, low Hz, high Hz
    auto pr = [] (const char* name, float am, float ti, float bo, float cu, float sp, float re, float lo, float hi)
    { return FactoryPreset { name, { { "amount", am }, { "tilt", ti }, { "boost", bo }, { "cut", cu }, { "speed", sp }, { "resolution", re },
                                     { "low", lo }, { "high", hi }, { "gate", -50.0f }, { "hold", 0.0f }, { "mix", 100.0f }, { "delta", 0.0f }, { "output", 0.0f } } }; };
    static const std::vector<FactoryPreset> presets {
        pr ("Init",                     50, -3.0f, 4, 6, 3,  1.0f, 30, 18000),
        pr ("Master Subtle",            30, -3.0f, 2, 3, 6,  1.5f, 30, 18000),
        pr ("Master Balanced",          60, -3.0f, 4, 6, 3,  1.0f, 30, 18000),
        pr ("Darker Target",            50, -4.5f, 4, 6, 3,  1.0f, 30, 18000),
        pr ("Brighter Target",          50, -2.0f, 4, 6, 3,  1.0f, 30, 18000),
        pr ("Broad Strokes",            70, -3.0f, 3, 4, 5,  3.0f, 30, 18000),
        pr ("Detailed (Narrow)",        50, -3.0f, 3, 6, 2,  0.33f, 40, 16000),
        pr ("Mids & Highs Only",        60, -3.0f, 4, 6, 3,  1.0f, 250, 18000),
        pr ("Bus Glue (Slow)",          40, -3.0f, 3, 3, 12, 1.5f, 30, 18000),
    };
    return presets;
}

void TonalBalanceProcessor::applyFactoryPreset (int index)
{
    const auto& list = factoryPresets();
    if (index < 0 || index >= (int) list.size()) return;
    for (const auto& [id, value] : list[(size_t) index].values)
        if (auto* p = state.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void TonalBalanceProcessor::getStateInformation (MemoryBlock& destData)
{
    auto s = state.copyState();
    s.setProperty ("formatVersion", 1, nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, destData);
}

void TonalBalanceProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (state.state.getType()))
            state.replaceState (ValueTree::fromXml (*xml));
}

AudioProcessorEditor* TonalBalanceProcessor::createEditor() { return new TonalBalanceEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new TonalBalanceProcessor(); }
