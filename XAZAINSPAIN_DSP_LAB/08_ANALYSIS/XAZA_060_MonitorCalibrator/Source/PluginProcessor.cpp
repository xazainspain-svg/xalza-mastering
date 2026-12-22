#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;
using xaza::mcal::Params;

AudioProcessorValueTreeState::ParameterLayout MonitorCalibratorProcessor::createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout l;
    auto num = [] (const String& id, const String& name, NormalisableRange<float> r, float def, const String& unit, int decimals)
    {
        return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def,
                   AudioParameterFloatAttributes().withLabel (unit)
                       .withStringFromValueFunction ([unit, decimals] (float v, int) { return String (v, decimals) + (unit.isEmpty() ? "" : " " + unit); }));
    };
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "enabled", 1 }, "Correction", true));
    l.add (num ("amount", "Amount", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f, "%", 0));
    l.add (num ("maxboost", "Max Boost", NormalisableRange<float> (0.0f, 12.0f, 0.1f), 6.0f, "dB", 1));
    l.add (num ("maxcut", "Max Cut", NormalisableRange<float> (0.0f, 24.0f, 0.1f), 18.0f, "dB", 1));
    l.add (num ("tilt", "Tilt", NormalisableRange<float> (-1.5f, 1.5f, 0.01f), 0.0f, "dB/oct", 2));
    NormalisableRange<float> lo (20.0f, 500.0f, 1.0f); lo.setSkewForCentre (80.0f);
    l.add (num ("low", "Low Limit", lo, 20.0f, "Hz", 0));
    NormalisableRange<float> hi (2000.0f, 20000.0f, 1.0f); hi.setSkewForCentre (8000.0f);
    l.add (num ("high", "High Limit", hi, 20000.0f, "Hz", 0));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "smoothing", 1 }, "Smoothing", StringArray { "1/3 oct", "1/6 oct", "1/12 oct", "1/24 oct" }, 1));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "phase", 1 }, "Phase", StringArray { "Minimum", "Linear" }, 0));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "safegain", 1 }, "Safe Gain", true));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "bypass", 1 }, "Bypass", false));
    return l;
}

MonitorCalibratorProcessor::MonitorCalibratorProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "XazaMonitorCalibrator", createLayout())
{
    bypassParam = dynamic_cast<AudioParameterBool*> (state.getParameter ("bypass"));
}

bool MonitorCalibratorProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo()) return false;
    return layouts.getMainInputChannelSet() == out;
}

Params MonitorCalibratorProcessor::readParams() const
{
    auto v = [this] (const String& id) { return state.getRawParameterValue (id)->load(); };
    Params p;
    p.enabled = v ("enabled") > 0.5f; p.amount = v ("amount") / 100.0;
    p.maxBoostDb = v ("maxboost"); p.maxCutDb = v ("maxcut"); p.tiltDbOct = v ("tilt");
    p.lowHz = v ("low"); p.highHz = v ("high"); p.smoothing = (int) v ("smoothing");
    p.linearPhase = v ("phase") > 0.5f; p.safeGain = v ("safegain") > 0.5f;
    return p;
}

void MonitorCalibratorProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, jmax (16, samplesPerBlock), jmax (1, getTotalNumOutputChannels()));
    {
        const SpinLock::ScopedLockType l (measLock);
        engine.setMeasurement (measUi);
        measChanged = false;
    }
    engine.snapParams (readParams());
    engine.applyMeasurementNow();
    measForAudio.reserve (xaza::mcal::maxPoints);
    currentLatency = engine.latency();
    setLatencySamples (currentLatency);
    bypassDelay.prepare (2, engine.latencyFor (true)); bypassDelay.setDelay (currentLatency);
    bypassMix.prepare (sampleRate, 0.02, bypassParam->get() ? 1.0 : 0.0);
    for (auto& d : dryScratch) d.assign ((size_t) jmax (16, samplesPerBlock), 0.0f);
}

void MonitorCalibratorProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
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

    if (measChanged.load())
    {
        const SpinLock::ScopedTryLockType l (measLock);
        if (l.isLocked()) { engine.setMeasurement (measForAudio); measChanged = false; }   // capacity reserved: no allocation
    }
    engine.setParams (readParams());
    float* ptrs[2] = { buffer.getWritePointer (0), chans > 1 ? buffer.getWritePointer (1) : nullptr };
    engine.process (ptrs, n);
    if (engine.latency() != currentLatency)   // phase mode switched (applied by the engine at once)
    {
        currentLatency = engine.latency();
        bypassDelay.setDelay (currentLatency);
        setLatencySamples (currentLatency);
    }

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

const std::vector<MonitorCalibratorProcessor::FactoryPreset>& MonitorCalibratorProcessor::factoryPresets()
{
    // amount %, max boost dB, max cut dB, tilt dB/oct, low Hz, high Hz, smoothing (0 1/3 .. 3 1/24), phase (0 min, 1 lin), safe gain
    struct P { const char* name; float am, mb, mc, ti, lo, hi, sm, ph, sg; };
    static const P list[] = {
        { "Init",                  100, 6, 18,  0.0f,  20, 20000, 1, 0, 1 },
        { "Gentle Room",            70, 3, 12,  0.0f,  20,  2000, 0, 0, 1 },
        { "Full Range",            100, 6, 18,  0.0f,  20, 20000, 1, 0, 1 },
        { "Low End Only",          100, 3, 18,  0.0f,  20,   500, 1, 0, 1 },
        { "Headphones Detailed",   100, 6, 18,  0.0f,  20, 16000, 2, 0, 1 },
        { "Linear Phase Mixing",   100, 6, 18,  0.0f,  20, 20000, 1, 1, 1 },
        { "Warm Tilt",             100, 6, 18, -0.5f,  20, 20000, 1, 0, 1 },
        { "Bright Tilt",           100, 6, 18,  0.3f,  20, 20000, 1, 0, 1 },
    };
    static const std::vector<FactoryPreset> presets = []
    {
        std::vector<FactoryPreset> v;
        for (const auto& p : list)
            v.push_back ({ p.name, { { "amount", p.am }, { "maxboost", p.mb }, { "maxcut", p.mc }, { "tilt", p.ti }, { "low", p.lo }, { "high", p.hi },
                                     { "smoothing", p.sm }, { "phase", p.ph }, { "safegain", p.sg }, { "enabled", 1.0f } } });
        return v;
    }();
    return presets;
}

int MonitorCalibratorProcessor::loadMeasurementText (const String& text, const String& name)
{
    auto pts = xaza::mcal::parseMeasurement (text.toStdString());
    {
        const SpinLock::ScopedLockType l (measLock);
        measUi = pts;
        measForAudio.reserve (xaza::mcal::maxPoints);
        measForAudio.assign (pts.begin(), pts.end());
        measName = pts.empty() ? String() : name;
        measChanged = true;
    }
    return (int) pts.size();
}

void MonitorCalibratorProcessor::applyFactoryPreset (int index)
{
    const auto& list = factoryPresets();
    if (index < 0 || index >= (int) list.size()) return;
    for (const auto& [id, value] : list[(size_t) index].values)
        if (auto* p = state.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void MonitorCalibratorProcessor::getStateInformation (MemoryBlock& destData)
{
    auto s = state.copyState();
    s.setProperty ("formatVersion", 1, nullptr);
    {
        const SpinLock::ScopedLockType l (measLock);
        String t;
        for (const auto& p : measUi) t << String (p.hz, 4) << " " << String (p.db, 4) << "\n";
        s.setProperty ("measurement", t, nullptr);
        s.setProperty ("measurementName", measName, nullptr);
    }
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, destData);
}

void MonitorCalibratorProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (state.state.getType()))
        {
            auto vt = ValueTree::fromXml (*xml);
            loadMeasurementText (vt.getProperty ("measurement").toString(), vt.getProperty ("measurementName").toString());
            state.replaceState (vt);
        }
}

AudioProcessorEditor* MonitorCalibratorProcessor::createEditor() { return new MonitorCalibratorEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new MonitorCalibratorProcessor(); }
