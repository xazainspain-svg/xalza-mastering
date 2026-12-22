#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;
namespace cr = xaza::bbd;

const StringArray& BucketDelayProcessor::noteNames()
{
    static const StringArray n { "1/64", "1/32T", "1/32", "1/16T", "1/32D", "1/16", "1/8T", "1/16D", "1/8", "1/4T", "1/8D", "1/4", "1/2T", "1/4D", "1/2", "1/2D", "1/1" };
    return n;
}

double BucketDelayProcessor::noteBeats (int index)
{
    static const double b[] = { 1.0 / 16, 1.0 / 12, 1.0 / 8, 1.0 / 6, 3.0 / 16, 1.0 / 4, 1.0 / 3, 3.0 / 8, 1.0 / 2, 2.0 / 3, 3.0 / 4, 1.0, 4.0 / 3, 3.0 / 2, 2.0, 3.0, 4.0 };
    return b[jlimit (0, 16, index)];
}

AudioProcessorValueTreeState::ParameterLayout BucketDelayProcessor::createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout l;
    auto num = [] (const String& id, const String& name, NormalisableRange<float> r, float def, const String& unit, int decimals)
    {
        return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def,
                   AudioParameterFloatAttributes().withLabel (unit)
                       .withStringFromValueFunction ([unit, decimals] (float v, int) { return String (v, decimals) + (unit.isEmpty() ? "" : " " + unit); }));
    };
    auto skewed = [] (float a, float b, float step, float centre) { NormalisableRange<float> r (a, b, step); r.setSkewForCentre (centre); return r; };
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "mode", 1 }, "Mode", StringArray { "Single", "Dual", "Ping-Pong" }, 0));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "stages", 1 }, "Line", StringArray { "Short 2048", "Medium 4096", "Long 8192" }, 1));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "sync", 1 }, "Sync", true));
    l.add (num ("timeL", "Time L", skewed (10.0f, 2000.0f, 0.1f, 300.0f), 300.0f, "ms", 1));
    l.add (num ("timeR", "Time R", skewed (10.0f, 2000.0f, 0.1f, 300.0f), 450.0f, "ms", 1));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "noteL", 1 }, "Note L", noteNames(), 10));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "noteR", 1 }, "Note R", noteNames(), 11));
    l.add (num ("feedback", "Feedback", NormalisableRange<float> (0.0f, 120.0f, 0.1f), 40.0f, "%", 0));
    l.add (num ("lowCut", "Low Cut", skewed (20.0f, 1000.0f, 1.0f, 150.0f), 80.0f, "Hz", 0));
    l.add (num ("drive", "Drive", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 30.0f, "%", 0));
    l.add (num ("modRate", "Mod Rate", skewed (0.1f, 10.0f, 0.01f, 1.0f), 0.6f, "Hz", 2));
    l.add (num ("modDepth", "Mod Depth", NormalisableRange<float> (0.0f, 50.0f, 0.1f), 6.0f, "cents", 1));
    l.add (num ("width", "Width", NormalisableRange<float> (0.0f, 150.0f, 0.1f), 100.0f, "%", 0));
    l.add (num ("mix", "Mix", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 30.0f, "%", 0));
    l.add (num ("output", "Output", NormalisableRange<float> (-18.0f, 12.0f, 0.01f), 0.0f, "dB", 1));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "bypass", 1 }, "Bypass", false));
    return l;
}

BucketDelayProcessor::BucketDelayProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "XazaBucketDelay", createLayout())
{
    bypassParam = dynamic_cast<AudioParameterBool*> (state.getParameter ("bypass"));
    engine.prepare (48000.0);
}

bool BucketDelayProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo()) return false;
    const auto in = layouts.getMainInputChannelSet();
    return in == out || (in == AudioChannelSet::mono() && out == AudioChannelSet::stereo());
}

cr::Settings BucketDelayProcessor::settings() const
{
    auto v = [this] (const char* id) { return state.getRawParameterValue (id)->load(); };
    cr::Settings s;
    s.mode = (cr::Mode) jlimit (0, 2, (int) v ("mode"));
    s.stages = (cr::Stages) jlimit (0, 2, (int) v ("stages"));
    if (v ("sync") > 0.5f)
    {
        const double beat = 60000.0 / jlimit (20.0, 400.0, bpm.load());
        s.timeMsL = (float) jlimit (10.0, 2000.0, beat * noteBeats ((int) v ("noteL")));
        s.timeMsR = (float) jlimit (10.0, 2000.0, beat * noteBeats ((int) v ("noteR")));
    }
    else { s.timeMsL = v ("timeL"); s.timeMsR = v ("timeR"); }
    s.feedback = v ("feedback") * 0.01f; s.lowCut = v ("lowCut"); s.drive = v ("drive") * 0.01f;
    s.modRate = v ("modRate"); s.modCents = v ("modDepth"); s.width = v ("width") * 0.01f; s.mix = v ("mix") * 0.01f;
    return s;
}

void BucketDelayProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    preparedRate = sampleRate;
    engine.prepare (sampleRate);
    setLatencySamples (0);
    bypassMix.prepare (sampleRate, 0.02, bypassParam->get() ? 1.0 : 0.0);
    outGain.prepare (sampleRate, 0.02, xaza::dsp::dbToGain (state.getRawParameterValue ("output")->load()));
    for (auto& d : dryScratch) d.assign ((size_t) jmax (16, samplesPerBlock), 0.0f);
    monoScratch.assign ((size_t) jmax (16, samplesPerBlock), 0.0f);
    engine.setSettings (settings());
    engine.reset();
}

void BucketDelayProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    const xazaui::VisualTap::Block visualBlock (visualTap, buffer);
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int inCh = getTotalNumInputChannels(), outCh = jmin (2, getTotalNumOutputChannels(), buffer.getNumChannels());
    if (n == 0 || outCh == 0) return;
    if (inCh == 1 && outCh == 2) buffer.copyFrom (1, 0, buffer, 0, 0, n);

    bypassMix.setTarget (bypassParam->get() ? 1.0 : 0.0);
    const bool bypassActive = bypassMix.isSmoothing() || bypassMix.getCurrent() > 0.0;
    if (bypassActive)
    {
        if ((int) dryScratch[0].size() < n) for (auto& d : dryScratch) d.resize ((size_t) n);
        for (int c = 0; c < outCh; ++c) std::copy (buffer.getReadPointer (c), buffer.getReadPointer (c) + n, dryScratch[(size_t) c].begin());
    }
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto b = pos->getBpm()) bpm = *b;
    float* io[2] = { buffer.getWritePointer (0), outCh > 1 ? buffer.getWritePointer (1) : nullptr };
    if ((int) monoScratch.size() < n) monoScratch.resize ((size_t) n);
    if (outCh == 1) std::copy (io[0], io[0] + n, monoScratch.begin());
    engine.setSettings (settings());
    engine.process (io[0], outCh > 1 ? io[1] : monoScratch.data(), n);
    float pk = 0.0f;
    for (int c = 0; c < outCh; ++c) pk = jmax (pk, buffer.getMagnitude (c, 0, n));
    wetLevel = jmax (Decibels::gainToDecibels (pk, -120.0f), wetLevel.load() - 1.0f);

    outGain.setTarget (xaza::dsp::dbToGain (state.getRawParameterValue ("output")->load()));
    for (int i = 0; i < n; ++i)
    {
        const float g = (float) outGain.next();
        for (int c = 0; c < outCh; ++c) io[c][i] *= g;
    }
    if (bypassActive)
        for (int i = 0; i < n; ++i)
        {
            const float b = (float) bypassMix.next();
            for (int c = 0; c < outCh; ++c) io[c][i] += b * (dryScratch[(size_t) c][(size_t) i] - io[c][i]);
        }
    for (int c = outCh; c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, n);
}

const std::vector<BucketDelayProcessor::FactoryPreset>& BucketDelayProcessor::factoryPresets()
{
    // mode, line, sync, note L, note R, time L, time R, feedback %, low cut, drive %, mod rate, mod depth cents, width %, mix %
    struct P { const char* name; float md, st, sy, nl, nr, tl, tr, fb, lc, dr, mr, mdp, wi, mx; };
    static const P list[] = {
        { "Init",               0, 1, 1, 10, 11, 300, 450,  40,  80, 30, 0.6f,  6, 100, 30 },
        { "Dark Slap",          0, 0, 0, 10, 11, 110, 110,  15, 120, 45, 0.8f,  4, 100, 35 },
        { "Warm Dotted Eighth", 0, 1, 1, 10, 11, 300, 450,  45, 150, 25, 0.5f,  5, 100, 25 },
        { "Ping-Pong Quarter",  2, 2, 1, 11, 11, 500, 500,  50, 200, 20, 0.4f,  6, 100, 25 },
        { "Chorused Echo",      1, 2, 1,  8, 10, 250, 375,  35, 120, 15, 2.5f, 14, 130, 30 },
        { "Long Murky Tail",    0, 0, 1, 14, 14, 900, 900,  70, 150, 35, 0.3f,  8, 100, 30 },
        { "Runaway Oscillation",0, 1, 0, 10, 11, 180, 180, 108, 250, 70, 0.2f, 10, 110, 35 },
        { "Vocal Space",        0, 2, 1, 11, 11, 400, 400,  30, 200, 10, 0.6f,  4, 100, 20 },
    };
    static const std::vector<FactoryPreset> presets = []
    {
        std::vector<FactoryPreset> v;
        for (const auto& p : list)
            v.push_back ({ p.name, { { "mode", p.md }, { "stages", p.st }, { "sync", p.sy }, { "noteL", p.nl }, { "noteR", p.nr }, { "timeL", p.tl }, { "timeR", p.tr },
                                     { "feedback", p.fb }, { "lowCut", p.lc }, { "drive", p.dr }, { "modRate", p.mr }, { "modDepth", p.mdp },
                                     { "width", p.wi }, { "mix", p.mx } } });
        return v;
    }();
    return presets;
}

void BucketDelayProcessor::applyFactoryPreset (int index)
{
    const auto& list = factoryPresets();
    if (index < 0 || index >= (int) list.size()) return;
    for (const auto& [id, value] : list[(size_t) index].values)
        if (auto* p = state.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void BucketDelayProcessor::getStateInformation (MemoryBlock& destData)
{
    auto s = state.copyState();
    s.setProperty ("formatVersion", 1, nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, destData);
}

void BucketDelayProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (state.state.getType()))
            state.replaceState (ValueTree::fromXml (*xml));
}

AudioProcessorEditor* BucketDelayProcessor::createEditor() { return new BucketDelayEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new BucketDelayProcessor(); }
