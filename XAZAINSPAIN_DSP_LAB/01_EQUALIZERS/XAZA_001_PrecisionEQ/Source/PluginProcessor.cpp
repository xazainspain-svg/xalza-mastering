#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "../DSP/MixDelta.h"

using namespace juce;
using namespace xaza::eq;

namespace
{
const char* fieldNames[] = { "on", "type", "freq", "gain", "q", "slope", "route", "dyn", "thresh", "ratio", "attack", "release", "range", "reso", "sens", "width", "track", "harm" };
enum Field { fOn, fType, fFreq, fGain, fQ, fSlope, fRoute, fDyn, fThresh, fRatio, fAttack, fRelease, fRange, fReso, fSens, fWidth, fTrack, fHarm, numFields };

NormalisableRange<float> logRange (float lo, float hi)
{
    return { lo, hi,
             [] (float a, float b, float t) { return a * std::pow (b / a, t); },
             [] (float a, float b, float v) { return std::log (v / a) / std::log (b / a); },
             [] (float, float, float v) { return v; } };
}

// bands 1-8 keep their 1.0.0 defaults (state compatibility); 9-24 are bells spread over the spectrum
float defaultFreq (int b)
{
    static const float f8[8] = { 30.0f, 100.0f, 250.0f, 800.0f, 2500.0f, 6000.0f, 10000.0f, 18000.0f };
    return b < 8 ? f8[b] : (float) (40.0 * std::pow (400.0, (b - 8) / 15.0));
}
BandType defaultType (int b)
{
    static const BandType t8[8] = { BandType::LowCut, BandType::LowShelf, BandType::Bell, BandType::Bell,
                                    BandType::Bell, BandType::Bell, BandType::HighShelf, BandType::HighCut };
    return b < 8 ? t8[b] : BandType::Bell;
}
String msText (float v, int) { return v < 10.0f ? String (v, 2) + " ms" : String (v, 0) + " ms"; }
}

AudioProcessorValueTreeState::ParameterLayout PrecisionEqProcessor::createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout l;
    StringArray types, slopes, routes;
    for (int t = 0; t < 7; ++t) types.add (typeName ((BandType) t));
    for (int s : slopesDbPerOct) slopes.add (String (s) + " dB/oct");
    for (int r = 0; r < 5; ++r) routes.add (routeName ((Route) r));

    for (int b = 0; b < numBands; ++b)
    {
        const String n = "Band " + String (b + 1) + " ";
        auto group = std::make_unique<AudioProcessorParameterGroup> ("band" + String (b + 1), n.trim(), "|");
        group->addChild (std::make_unique<AudioParameterBool> (ParameterID { pid (b, "on"), 1 }, n + "On", false));
        group->addChild (std::make_unique<AudioParameterChoice> (ParameterID { pid (b, "type"), 1 }, n + "Type", types, (int) defaultType (b)));
        group->addChild (std::make_unique<AudioParameterFloat> (ParameterID { pid (b, "freq"), 1 }, n + "Frequency", logRange ((float) minFreq, (float) maxFreq), defaultFreq (b),
            AudioParameterFloatAttributes().withLabel ("Hz").withStringFromValueFunction ([] (float v, int)
                { return v >= 1000.0f ? String (v / 1000.0f, 2) + " kHz" : String (v, 1) + " Hz"; })));
        group->addChild (std::make_unique<AudioParameterFloat> (ParameterID { pid (b, "gain"), 1 }, n + "Gain", NormalisableRange<float> (-30.0f, 30.0f, 0.01f), 0.0f,
            AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction ([] (float v, int) { return String (v, 2) + " dB"; })));
        group->addChild (std::make_unique<AudioParameterFloat> (ParameterID { pid (b, "q"), 1 }, n + "Q", logRange (0.1f, 40.0f), 0.707f,
            AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v, 3); })));
        group->addChild (std::make_unique<AudioParameterChoice> (ParameterID { pid (b, "slope"), 1 }, n + "Slope", slopes, 3));
        group->addChild (std::make_unique<AudioParameterChoice> (ParameterID { pid (b, "route"), 1 }, n + "Route", routes, 0));
        auto dB = [] (float v, int) { return String (v, 1) + " dB"; };
        group->addChild (std::make_unique<AudioParameterBool> (ParameterID { pid (b, "dyn"), 1 }, n + "Dynamic", false));
        group->addChild (std::make_unique<AudioParameterFloat> (ParameterID { pid (b, "thresh"), 1 }, n + "Threshold", NormalisableRange<float> (-60.0f, 0.0f, 0.1f), -20.0f,
            AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (dB)));
        group->addChild (std::make_unique<AudioParameterFloat> (ParameterID { pid (b, "ratio"), 1 }, n + "Ratio", logRange (1.0f, 20.0f), 2.0f,
            AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v, 2) + ":1"; })));
        group->addChild (std::make_unique<AudioParameterFloat> (ParameterID { pid (b, "attack"), 1 }, n + "Attack", logRange (0.1f, 200.0f), 10.0f,
            AudioParameterFloatAttributes().withLabel ("ms").withStringFromValueFunction (msText)));
        group->addChild (std::make_unique<AudioParameterFloat> (ParameterID { pid (b, "release"), 1 }, n + "Release", logRange (5.0f, 2000.0f), 120.0f,
            AudioParameterFloatAttributes().withLabel ("ms").withStringFromValueFunction (msText)));
        group->addChild (std::make_unique<AudioParameterFloat> (ParameterID { pid (b, "range"), 1 }, n + "Range", NormalisableRange<float> (-24.0f, 24.0f, 0.1f), -6.0f,
            AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (dB)));
        group->addChild (std::make_unique<AudioParameterBool> (ParameterID { pid (b, "reso"), 1 }, n + "Resonance", false));
        group->addChild (std::make_unique<AudioParameterFloat> (ParameterID { pid (b, "sens"), 1 }, n + "Sensitivity", NormalisableRange<float> (0.0f, 24.0f, 0.1f), 6.0f,
            AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (dB)));
        group->addChild (std::make_unique<AudioParameterFloat> (ParameterID { pid (b, "width"), 1 }, n + "Envelope Width", logRange (0.25f, 4.0f), 1.0f,
            AudioParameterFloatAttributes().withLabel ("oct").withStringFromValueFunction ([] (float v, int) { return String (v, 2) + " oct"; })));
        group->addChild (std::make_unique<AudioParameterBool> (ParameterID { pid (b, "track"), 1 }, n + "Track Pitch", false));
        group->addChild (std::make_unique<AudioParameterInt> (ParameterID { pid (b, "harm"), 1 }, n + "Harmonic", 1, 16, 1,
            AudioParameterIntAttributes().withStringFromValueFunction ([] (int v, int) { return v == 1 ? String ("f0") : String (v) + " x f0"; })));
        l.add (std::move (group));
    }
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "output", 1 }, "Output", NormalisableRange<float> (-24.0f, 24.0f, 0.01f), 0.0f,
        AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction ([] (float v, int) { return String (v, 2) + " dB"; })));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "autogain", 1 }, "Auto Gain", false));
    auto pct = [] (float v, int) { return String (v, 0) + " %"; };
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "r_depth", 1 }, "Resonance Depth", NormalisableRange<float> (0.0f, 200.0f, 1.0f), 100.0f,
        AudioParameterFloatAttributes().withLabel ("%").withStringFromValueFunction (pct)));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "r_sharp", 1 }, "Resonance Sharpness", NormalisableRange<float> (-12.0f, 12.0f, 0.1f), 0.0f,
        AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction ([] (float v, int) { return (v > 0 ? "+" : "") + String (v, 1) + " dB"; })));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "r_select", 1 }, "Resonance Selectivity", logRange (0.5f, 2.0f), 1.0f,
        AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v, 2) + " x"; })));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "r_speed", 1 }, "Resonance Speed", logRange (0.25f, 4.0f), 1.0f,
        AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v, 2) + " x time"; })));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "mix", 1 }, "Mix", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f,
        AudioParameterFloatAttributes().withLabel ("%").withStringFromValueFunction (pct)));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "delta", 1 }, "Delta", false));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "bypass", 1 }, "Bypass", false));
    return l;
}

PrecisionEqProcessor::PrecisionEqProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "XazaPrecisionEQ", createLayout())
{
    bypassParam = dynamic_cast<AudioParameterBool*> (state.getParameter ("bypass"));
    for (int b = 0; b < numBands; ++b)
        for (int f = 0; f < numFields; ++f)
            bandParams[(size_t) b][(size_t) f] = state.getRawParameterValue (pid (b, fieldNames[f]));
    outputParam = state.getRawParameterValue ("output");
    autoGainParam = state.getRawParameterValue ("autogain");
}

bool PrecisionEqProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo()) return false;
    return layouts.getMainInputChannelSet() == out;
}

Params PrecisionEqProcessor::readParams() const
{
    Params p;
    for (int b = 0; b < numBands; ++b)
    {
        const auto& v = bandParams[(size_t) b];
        auto& d = p.bands[(size_t) b];
        d.on = v[fOn]->load() > 0.5f;
        d.type = (BandType) jlimit (0, 6, (int) v[fType]->load());
        d.freq = v[fFreq]->load();
        d.gainDb = v[fGain]->load();
        d.q = v[fQ]->load();
        d.slope = jlimit (0, numSlopes - 1, (int) v[fSlope]->load());
        d.route = (Route) jlimit (0, 4, (int) v[fRoute]->load());
        d.dynamic = v[fDyn]->load() > 0.5f;
        d.thresholdDb = v[fThresh]->load();
        d.ratio = v[fRatio]->load();
        d.attackMs = v[fAttack]->load();
        d.releaseMs = v[fRelease]->load();
        d.rangeDb = v[fRange]->load();
        d.resonance = v[fReso]->load() > 0.5f;
        d.sensDb = v[fSens]->load();
        d.widthOct = v[fWidth]->load();
        d.track = v[fTrack]->load() > 0.5f;
        d.harmonic = jlimit (1, 16, (int) std::lround (v[fHarm]->load()));
    }
    p.outputDb = outputParam->load();
    p.autoGain = autoGainParam->load() > 0.5f;
    p.resoDepthScale = state.getRawParameterValue ("r_depth")->load() * 0.01;
    p.resoSharpDb = state.getRawParameterValue ("r_sharp")->load();
    p.resoSelect = state.getRawParameterValue ("r_select")->load();
    p.resoSpeed = state.getRawParameterValue ("r_speed")->load();
    return p;
}

void PrecisionEqProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    const int chans = jmax (1, getTotalNumOutputChannels());
    sampleRateForDisplay = sampleRate;
    engine.prepare (sampleRate, jmax (16, samplesPerBlock), chans);
    engine.snapParams (readParams());
    reportedLatency = engine.latency();
    setLatencySamples (reportedLatency);
    for (auto& d : dryDelay) std::fill (d.begin(), d.end(), 0.0f);
    dryPos = 0;
    bypassMix.prepare (sampleRate, 0.02, bypassParam->get() ? 1.0 : 0.0);
    mixSmooth.prepare (sampleRate, 0.02, state.getRawParameterValue ("mix")->load() * 0.01);
    deltaSmooth.prepare (sampleRate, 0.02, state.getRawParameterValue ("delta")->load() > 0.5f ? 1.0 : 0.0);
    for (auto& d : dryScratch) d.assign ((size_t) jmax (16, samplesPerBlock), 0.0f);
    analyserFifo.reset();
}

void PrecisionEqProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    const xazaui::VisualTap::Block visualBlock (visualTap, buffer);
    const struct Busy { std::atomic<bool>& f; explicit Busy (std::atomic<bool>& x) : f (x) { f = true; } ~Busy() { f = false; } } busy { isProcessing };
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples(), chans = jmin (2, buffer.getNumChannels());
    for (int c = getTotalNumInputChannels(); c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, n);
    if (n == 0) return;

    bypassMix.setTarget (bypassParam->get() ? 1.0 : 0.0);
    const bool bypassActive = bypassMix.isSmoothing() || bypassMix.getCurrent() > 0.0;
    engine.setParams (readParams());
    if (engine.latency() != reportedLatency)   // resonance mode switched on/off: tell the host
    {
        reportedLatency = engine.latency();
        setLatencySamples (reportedLatency);
    }
    if ((int) dryScratch[0].size() < n)
        for (auto& d : dryScratch) d.resize ((size_t) n);   // only if the host exceeds the announced block size
    // dry path for bypass, delayed by the reported latency (always written, so it is valid when bypass engages)
    for (int i = 0; i < n; ++i)
    {
        for (int c = 0; c < chans; ++c)
        {
            auto& d = dryDelay[(size_t) c];
            d[(size_t) dryPos] = buffer.getSample (c, i);
            dryScratch[(size_t) c][(size_t) i] = d[(size_t) ((dryPos - reportedLatency + dryDelaySize) % dryDelaySize)];
        }
        dryPos = (dryPos + 1) % dryDelaySize;
    }
    float* ptrs[2] = { buffer.getWritePointer (0), chans > 1 ? buffer.getWritePointer (1) : nullptr };
    engine.process (ptrs, n);

    mixSmooth.setTarget (state.getRawParameterValue ("mix")->load() * 0.01);
    deltaSmooth.setTarget (state.getRawParameterValue ("delta")->load() > 0.5f ? 1.0 : 0.0);
    for (int c = 0; c < chans; ++c)   // the same smoother values on both channels
    {
        auto m = mixSmooth; auto d = deltaSmooth;
        applyMixDelta (buffer.getWritePointer (c), dryScratch[(size_t) c].data(), n, c + 1 < chans ? m : mixSmooth, c + 1 < chans ? d : deltaSmooth);
    }
    if (bypassActive)   // the dry copy is delayed by the same latency as the processed path
        for (int i = 0; i < n; ++i)
        {
            const float b = (float) bypassMix.next();
            for (int c = 0; c < chans; ++c)
            {
                auto* d = buffer.getWritePointer (c);
                d[i] += b * (dryScratch[(size_t) c][(size_t) i] - d[i]);
            }
        }

    // analyser feed (mono sum); drops samples if the editor is closed and the FIFO is full
    const auto scope = analyserFifo.write (n);
    auto feed = [&] (int start, int size, int offset)
    {
        for (int i = 0; i < size; ++i)
        {
            float v = buffer.getSample (0, offset + i);
            if (chans > 1) v = 0.5f * (v + buffer.getSample (1, offset + i));
            analyserBuffer[(size_t) (start + i)] = v;
        }
    };
    if (scope.blockSize1 > 0) feed (scope.startIndex1, scope.blockSize1, 0);
    if (scope.blockSize2 > 0) feed (scope.startIndex2, scope.blockSize2, scope.blockSize1);
}

const std::vector<PrecisionEqProcessor::FactoryPreset>& PrecisionEqProcessor::factoryPresets()
{
    // values: { "bN_field", value } (type/slope/route as choice indices). Unlisted parameters are reset to defaults.
    static const std::vector<FactoryPreset> presets {
        { "Init", {} },
        { "Master Polish", { { "b1_on", 1 }, { "b1_type", 3 }, { "b1_freq", 25 }, { "b1_slope", 3 },
                             { "b2_on", 1 }, { "b2_freq", 90 }, { "b2_gain", 1.0f },
                             { "b4_on", 1 }, { "b4_freq", 350 }, { "b4_gain", -1.2f }, { "b4_q", 0.8f },
                             { "b7_on", 1 }, { "b7_freq", 12000 }, { "b7_gain", 1.5f } } },
        { "Air Lift (Mid/Side)", { { "b7_on", 1 }, { "b7_freq", 14000 }, { "b7_gain", 2.5f }, { "b7_route", 2 },
                                   { "b6_on", 1 }, { "b6_freq", 9000 }, { "b6_gain", 1.0f }, { "b6_q", 0.5f }, { "b6_route", 1 } } },
        { "Low-End Tidy", { { "b1_on", 1 }, { "b1_type", 3 }, { "b1_freq", 30 }, { "b1_slope", 4 },
                            { "b2_on", 1 }, { "b2_type", 3 }, { "b2_freq", 150 }, { "b2_slope", 1 }, { "b2_route", 2 },
                            { "b3_on", 1 }, { "b3_freq", 220 }, { "b3_gain", -2.0f }, { "b3_q", 1.2f } } },
        { "Vocal Presence", { { "b1_on", 1 }, { "b1_type", 3 }, { "b1_freq", 80 }, { "b1_slope", 3 },
                              { "b4_on", 1 }, { "b4_freq", 300 }, { "b4_gain", -2.0f }, { "b4_q", 1.0f },
                              { "b5_on", 1 }, { "b5_freq", 3200 }, { "b5_gain", 2.5f }, { "b5_q", 0.9f },
                              { "b7_on", 1 }, { "b7_freq", 11000 }, { "b7_gain", 2.0f } } },
        { "Dynamic Harshness Control", { { "b5_on", 1 }, { "b5_freq", 2800 }, { "b5_q", 2.5f }, { "b5_dyn", 1 }, { "b5_thresh", -30 }, { "b5_ratio", 3 }, { "b5_range", -4 },
                                         { "b6_on", 1 }, { "b6_freq", 6500 }, { "b6_q", 3.0f }, { "b6_dyn", 1 }, { "b6_thresh", -34 }, { "b6_ratio", 3 }, { "b6_attack", 3 }, { "b6_release", 60 }, { "b6_range", -5 } } },
        { "Dynamic Bass Control", { { "b2_on", 1 }, { "b2_type", 0 }, { "b2_freq", 70 }, { "b2_q", 1.2f }, { "b2_dyn", 1 }, { "b2_thresh", -14 }, { "b2_ratio", 2.5f }, { "b2_attack", 20 }, { "b2_release", 200 }, { "b2_range", -4 } } },
        { "Kick/Bass Separation", { { "b2_on", 1 }, { "b2_type", 0 }, { "b2_freq", 55 }, { "b2_gain", 2.0f }, { "b2_q", 1.4f },
                                    { "b3_on", 1 }, { "b3_freq", 110 }, { "b3_gain", -2.5f }, { "b3_q", 1.8f } } },
        { "Gentle Tilt Brighter", { { "b4_on", 1 }, { "b4_type", 6 }, { "b4_freq", 1000 }, { "b4_gain", 2.0f } } },
        { "Resonance Tamer (Vocal)", { { "b5_on", 1 }, { "b5_freq", 3500 }, { "b5_q", 0.5f }, { "b5_reso", 1 }, { "b5_sens", 6 }, { "b5_width", 1.0f },
                                       { "b5_ratio", 4 }, { "b5_attack", 5 }, { "b5_release", 80 }, { "b5_range", -6 } } },
        { "Harshness Smoother (Master)", { { "b6_on", 1 }, { "b6_type", 2 }, { "b6_freq", 2000 }, { "b6_reso", 1 }, { "b6_sens", 9 }, { "b6_width", 1.5f },
                                           { "b6_ratio", 3 }, { "b6_attack", 8 }, { "b6_release", 120 }, { "b6_range", -3 } } },
        { "Harmonic Tracker (Vocal)", { { "b3_on", 1 }, { "b3_track", 1 }, { "b3_harm", 1 }, { "b3_gain", 2.0f }, { "b3_q", 4.0f },
                                        { "b4_on", 1 }, { "b4_track", 1 }, { "b4_harm", 3 }, { "b4_gain", -3.0f }, { "b4_q", 6.0f },
                                        { "b5_on", 1 }, { "b5_track", 1 }, { "b5_harm", 5 }, { "b5_gain", 1.5f }, { "b5_q", 6.0f } } },
        { "Bass Fundamental Lock", { { "b2_on", 1 }, { "b2_type", 0 }, { "b2_track", 1 }, { "b2_harm", 1 }, { "b2_gain", 3.0f }, { "b2_q", 3.0f },
                                     { "b3_on", 1 }, { "b3_track", 1 }, { "b3_harm", 2 }, { "b3_gain", -2.0f }, { "b3_q", 5.0f } } },
    };
    return presets;
}

void PrecisionEqProcessor::applyFactoryPreset (int index)
{
    const auto& list = factoryPresets();
    if (index < 0 || index >= (int) list.size()) return;
    for (auto* p : getParameters())
        if (auto* rp = dynamic_cast<RangedAudioParameter*> (p); rp != nullptr && rp->getParameterID() != "bypass")
            rp->setValueNotifyingHost (rp->getDefaultValue());
    for (const auto& [id, value] : list[(size_t) index].values)
        if (auto* p = state.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void PrecisionEqProcessor::getStateInformation (MemoryBlock& destData)
{
    auto s = state.copyState();
    s.setProperty ("formatVersion", 1, nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, destData);
}

void PrecisionEqProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (state.state.getType()))
        {
            state.replaceState (ValueTree::fromXml (*xml));
            // report the latency of the restored settings now (hosts read it before the next processBlock)
            bool anyReso = false;
            for (const auto& b : readParams().bands) anyReso = anyReso || (b.on && b.resonance);
            if (getSampleRate() > 0.0 && ! isProcessing.load())
            {
                reportedLatency = anyReso ? ResonanceSuppressor::fftSizeFor (getSampleRate()) : 0;
                setLatencySamples (reportedLatency);
            }
        }
}

AudioProcessorEditor* PrecisionEqProcessor::createEditor() { return new PrecisionEqEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new PrecisionEqProcessor(); }
