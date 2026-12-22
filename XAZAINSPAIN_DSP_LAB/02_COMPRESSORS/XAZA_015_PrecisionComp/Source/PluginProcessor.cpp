#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;

namespace ids
{
    static const char* style = "style";     static const char* threshold = "threshold"; static const char* ratio = "ratio";
    static const char* knee = "knee";       static const char* range = "range";         static const char* attack = "attack";
    static const char* release = "release"; static const char* lookahead = "lookahead"; static const char* scHpf = "scHpf";
    static const char* scLpf = "scLpf";     static const char* audition = "audition";   static const char* link = "link";
    static const char* autoGain = "autoGain"; static const char* output = "output";     static const char* mix = "mix";
    static const char* bypass = "bypass";
}

AudioProcessorValueTreeState::ParameterLayout PrecisionCompProcessor::createLayout()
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
    auto toggle = [] (const char* id, const char* name, bool def) { return std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def); };
    auto freq = [] (const char* id, const char* name, float lo, float hi, float centre, float offBelow)
    {
        NormalisableRange<float> r (0.0f, hi, 1.0f); r.setSkewForCentre (centre);
        return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, 0.0f,
                   AudioParameterFloatAttributes().withLabel ("Hz").withStringFromValueFunction ([offBelow, lo] (float v, int) { return v < offBelow ? String ("Off") : String ((int) jmax (lo, v)) + " Hz"; }));
    };
    l.add (choice (ids::style, "Style", { "Clean", "Bus", "Vocal", "Bass", "Punch", "Opto" }, 0));
    l.add (num (ids::threshold, "Threshold", -60.0f, 0.0f, -18.0f, "dB", 1));
    l.add (num (ids::ratio, "Ratio", 1.0f, 20.0f, 4.0f, ":1", 1, 4.0f));
    l.add (num (ids::knee, "Knee", 0.0f, 24.0f, 6.0f, "dB", 1));
    l.add (num (ids::range, "Range", 0.0f, 60.0f, 60.0f, "dB", 1));
    l.add (num (ids::attack, "Attack", 0.05f, 250.0f, 5.0f, "ms", 2, 5.0f));
    l.add (num (ids::release, "Release", 10.0f, 2500.0f, 100.0f, "ms", 0, 150.0f));
    l.add (num (ids::lookahead, "Lookahead", 0.0f, 10.0f, 0.0f, "ms", 1));
    l.add (freq (ids::scHpf, "SC HPF", 20.0f, 1000.0f, 120.0f, 20.0f));
    l.add (freq (ids::scLpf, "SC LPF", 200.0f, 20000.0f, 2000.0f, 200.0f));
    l.add (toggle (ids::audition, "SC Audition", false));
    l.add (num (ids::link, "Stereo Link", 0.0f, 100.0f, 100.0f, "%", 0));
    l.add (toggle (ids::autoGain, "Auto Gain", false));
    l.add (num (ids::output, "Output", -24.0f, 24.0f, 0.0f, "dB", 1));
    l.add (num (ids::mix, "Mix", 0.0f, 100.0f, 100.0f, "%", 0));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { ids::bypass, 1 }, "Bypass", false));
    return l;
}

PrecisionCompProcessor::PrecisionCompProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "XazaPrecisionComp", createLayout())
{
    bypassParam = dynamic_cast<AudioParameterBool*> (state.getParameter (ids::bypass));
}

bool PrecisionCompProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo()) return false;
    return layouts.getMainInputChannelSet() == out;
}

xaza::prc::Params PrecisionCompProcessor::readParams() const
{
    auto v = [this] (const char* id) { return state.getRawParameterValue (id)->load(); };
    xaza::prc::Params p;
    p.style = (xaza::prc::Style) jlimit (0, 5, (int) v (ids::style));
    p.thresholdDb = v (ids::threshold);
    p.ratio = v (ids::ratio);
    p.kneeDb = v (ids::knee);
    p.rangeDb = v (ids::range);
    p.attackMs = v (ids::attack);
    p.releaseMs = v (ids::release);
    p.lookaheadMs = v (ids::lookahead);
    p.scHpfHz = v (ids::scHpf);
    p.scLpfHz = v (ids::scLpf);
    p.audition = v (ids::audition) > 0.5f;
    p.link = v (ids::link) * 0.01;
    p.autoGain = v (ids::autoGain) > 0.5f;
    p.outputDb = v (ids::output);
    p.mix = v (ids::mix) * 0.01;
    return p;
}

double PrecisionCompProcessor::staticCurveDb (double levelDb) const
{
    const auto p = readParams();
    return xaza::prc::steadyOutputDb (levelDb, p);
}

void PrecisionCompProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    const int chans = jmax (1, getTotalNumOutputChannels());
    engine.prepare (sampleRate, jmax (16, samplesPerBlock), chans);
    engine.snapParams (readParams());
    setLatencySamples (engine.latency());
    bypassDelay.prepare (2, engine.latency());
    bypassDelay.setDelay (engine.latency());
    bypassMix.prepare (sampleRate, 0.02, bypassParam->get() ? 1.0 : 0.0);
    for (auto& d : dryScratch) d.assign ((size_t) jmax (16, samplesPerBlock), 0.0f);
    historyInterval = jmax (64, (int) (sampleRate / 60.0));
}

void PrecisionCompProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    const xazaui::VisualTap::Block visualBlock (visualTap, buffer);
    ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples(), chans = jmin (2, buffer.getNumChannels());
    for (int c = getTotalNumInputChannels(); c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, n);
    if (n == 0) return;

    bypassMix.setTarget (bypassParam->get() ? 1.0 : 0.0);
    const bool bypassActive = bypassMix.isSmoothing() || bypassMix.getCurrent() > 0.0;
    if ((int) dryScratch[0].size() < n)
        for (auto& d : dryScratch) d.resize ((size_t) n);   // only if the host exceeds the announced block size
    for (int c = 0; c < chans; ++c)   // dry path delayed by the engine latency (always run, so the line stays current)
    {
        const float* src = buffer.getReadPointer (c);
        for (int i = 0; i < n; ++i) dryScratch[(size_t) c][(size_t) i] = bypassDelay.process (c, src[i]);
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

    auto& m = meters();
    accIn = jmax (accIn, m.inputPeakDb.load());
    accOut = jmax (accOut, m.outputPeakDb.load());
    accGr = jmin (accGr, m.gainReductionDb.load());
    historyCount += n;
    if (historyCount >= historyInterval)
    {
        const int w = historyWrite.load (std::memory_order_relaxed);
        history[(size_t) w].inDb.store (accIn, std::memory_order_relaxed);
        history[(size_t) w].outDb.store (accOut, std::memory_order_relaxed);
        history[(size_t) w].grDb.store (accGr, std::memory_order_relaxed);
        historyWrite.store ((w + 1) % historySize, std::memory_order_release);
        accIn = accOut = -120.0f; accGr = 0.0f;
        historyCount = 0;
    }
}

const std::vector<PrecisionCompProcessor::FactoryPreset>& PrecisionCompProcessor::factoryPresets()
{
    // style (0 Clean, 1 Bus, 2 Vocal, 3 Bass, 4 Punch, 5 Opto), threshold, ratio, knee, range, attack ms, release ms, lookahead ms, SC HPF, SC LPF, link %, auto gain, output dB, mix %
    auto pr = [] (const char* name, float st, float th, float ra, float kn, float rg, float at, float re, float la, float hp, float lp, float li, float ag, float out, float mx)
    { return FactoryPreset { name, { { "style", st }, { "threshold", th }, { "ratio", ra }, { "knee", kn }, { "range", rg }, { "attack", at }, { "release", re }, { "lookahead", la },
                                     { "scHpf", hp }, { "scLpf", lp }, { "link", li }, { "autoGain", ag }, { "output", out }, { "mix", mx } } }; };
    static const std::vector<FactoryPreset> presets {
        pr ("Init",                0, -18, 4.0,  6, 60,  5,  100, 0,   0,     0, 100, 0, 0, 100),
        pr ("Master Clean 2:1",    0, -20, 2.0, 12,  6, 20,  200, 2,  60,     0, 100, 0, 1, 100),
        pr ("Bus Glue",            1, -22, 2.0,  9, 12, 15,  250, 0,  80,     0, 100, 0, 2, 100),
        pr ("Vocal Even",          2, -26, 3.0,  8, 18,  3,  120, 0, 100,     0, 100, 0, 3, 100),
        pr ("Bass Control",        3, -24, 4.0,  6, 12, 15,  150, 0,   0,     0, 100, 0, 3, 100),
        pr ("Punch Drums",         4, -20, 6.0,  4, 15, 10,   80, 0,  60,     0, 100, 0, 3, 100),
        pr ("Opto Leveler",        5, -26, 3.0, 12, 15, 25,  400, 0,   0,     0, 100, 0, 3, 100),
        pr ("Peak Catch Lookahead",0, -10, 10.0, 2,  6, 0.5, 60,  5,   0, 12000, 100, 0, 0, 100),
    };
    return presets;
}

void PrecisionCompProcessor::applyFactoryPreset (int index)
{
    const auto& list = factoryPresets();
    if (index < 0 || index >= (int) list.size()) return;
    for (const auto& [id, value] : list[(size_t) index].values)
        if (auto* p = state.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void PrecisionCompProcessor::getStateInformation (MemoryBlock& destData)
{
    auto s = state.copyState();
    s.setProperty ("formatVersion", 1, nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, destData);
}

void PrecisionCompProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (state.state.getType()))
            state.replaceState (ValueTree::fromXml (*xml));
}

AudioProcessorEditor* PrecisionCompProcessor::createEditor() { return new PrecisionCompEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new PrecisionCompProcessor(); }
