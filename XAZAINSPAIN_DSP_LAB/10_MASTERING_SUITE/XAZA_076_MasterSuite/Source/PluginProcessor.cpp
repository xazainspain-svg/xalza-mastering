#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;
using namespace xaza::msu;

AudioProcessorValueTreeState::ParameterLayout MasterSuiteProcessor::createLayout()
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
    const StringArray mods { "-", "EQ", "DYNAMICS", "MULTIBAND", "SATURATE", "IMAGE", "LIMIT" };
    const int defSlot[] = { 1, 2, 3, 4, 5, 6 };
    for (int k = 0; k < 6; ++k)
        l.add (std::make_unique<AudioParameterChoice> (ParameterID { "slot" + String (k + 1), 1 }, "Slot " + String (k + 1), mods, defSlot[k]));
    auto onOff = [] (const String& id, const String& name, bool def) { return std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def); };
    // EQ (006 engine)
    l.add (onOff ("eq_on", "EQ On", true));
    l.add (num ("eq_lo_g", "EQ Low Gain", -12.0f, 12.0f, 0.0f, "dB", 1));
    l.add (num ("eq_lo_f", "EQ Low Freq", 20.0f, 500.0f, 80.0f, "Hz", 0, 100.0f));
    l.add (num ("eq_lm_g", "EQ Low-Mid Gain", -12.0f, 12.0f, 0.0f, "dB", 1));
    l.add (num ("eq_lm_f", "EQ Low-Mid Freq", 100.0f, 2000.0f, 400.0f, "Hz", 0, 450.0f));
    l.add (num ("eq_hm_g", "EQ High-Mid Gain", -12.0f, 12.0f, 0.0f, "dB", 1));
    l.add (num ("eq_hm_f", "EQ High-Mid Freq", 600.0f, 12000.0f, 2500.0f, "Hz", 0, 2700.0f));
    l.add (num ("eq_hi_g", "EQ High Gain", -12.0f, 12.0f, 0.0f, "dB", 1));
    l.add (num ("eq_hi_f", "EQ High Freq", 2000.0f, 20000.0f, 10000.0f, "Hz", 0, 6300.0f));
    l.add (onOff ("eq_auto", "EQ Auto Gain", true));
    // Dynamics (011 engine)
    l.add (onOff ("dyn_on", "Dyn On", true));
    l.add (num ("dyn_thr", "Dyn Threshold", -60.0f, 0.0f, -18.0f, "dB", 1));
    l.add (num ("dyn_ratio", "Dyn Ratio", 1.0f, 20.0f, 1.5f, ":1", 2, 3.0f));
    l.add (num ("dyn_att", "Dyn Attack", 0.1f, 200.0f, 30.0f, "ms", 1, 10.0f));
    l.add (num ("dyn_rel", "Dyn Release", 5.0f, 3000.0f, 200.0f, "ms", 0, 150.0f));
    l.add (num ("dyn_auto", "Dyn Auto Release", 0.0f, 100.0f, 50.0f, "%", 0));
    l.add (num ("dyn_makeup", "Dyn Makeup", -12.0f, 24.0f, 0.0f, "dB", 1));
    l.add (num ("dyn_mix", "Dyn Mix", 0.0f, 100.0f, 100.0f, "%", 0));
    // Multiband (025 engine, 3 bands)
    l.add (onOff ("mb_on", "Multi On", false));
    l.add (num ("mb_x1", "Multi Low/Mid", 40.0f, 1000.0f, 150.0f, "Hz", 0, 200.0f));
    l.add (num ("mb_x2", "Multi Mid/High", 1000.0f, 12000.0f, 3000.0f, "Hz", 0, 3500.0f));
    l.add (num ("mb_thr1", "Multi Low Threshold", -60.0f, 0.0f, -20.0f, "dB", 1));
    l.add (num ("mb_thr2", "Multi Mid Threshold", -60.0f, 0.0f, -20.0f, "dB", 1));
    l.add (num ("mb_thr3", "Multi High Threshold", -60.0f, 0.0f, -20.0f, "dB", 1));
    l.add (num ("mb_ratio", "Multi Ratio", 1.0f, 20.0f, 2.0f, ":1", 2, 3.0f));
    l.add (num ("mb_att", "Multi Attack", 0.1f, 200.0f, 10.0f, "ms", 1, 10.0f));
    l.add (num ("mb_rel", "Multi Release", 5.0f, 2000.0f, 150.0f, "ms", 0, 150.0f));
    // Saturate (032 engine)
    l.add (onOff ("sat_on", "Sat On", false));
    l.add (num ("sat_even", "Sat Even Drive", -12.0f, 24.0f, 0.0f, "dB", 1));
    l.add (num ("sat_evenmix", "Sat Even Amount", 0.0f, 100.0f, 30.0f, "%", 0));
    l.add (num ("sat_odd", "Sat Odd Drive", -12.0f, 24.0f, 0.0f, "dB", 1));
    l.add (num ("sat_oddmix", "Sat Odd Amount", 0.0f, 100.0f, 0.0f, "%", 0));
    // Image (056 engine)
    l.add (onOff ("img_on", "Image On", false));
    l.add (num ("img_w1", "Image Low Width", 0.0f, 200.0f, 100.0f, "%", 0));
    l.add (num ("img_w2", "Image Low-Mid Width", 0.0f, 200.0f, 100.0f, "%", 0));
    l.add (num ("img_w3", "Image High-Mid Width", 0.0f, 200.0f, 100.0f, "%", 0));
    l.add (num ("img_w4", "Image High Width", 0.0f, 200.0f, 100.0f, "%", 0));
    // Limit (045 engine)
    l.add (onOff ("lim_on", "Limit On", true));
    l.add (num ("lim_in", "Limit Input", -12.0f, 24.0f, 0.0f, "dB", 1));
    l.add (num ("lim_ceil", "Limit Ceiling", -12.0f, 0.0f, -1.0f, "dBTP", 1));
    l.add (num ("lim_rel", "Limit Release", 1.0f, 1000.0f, 80.0f, "ms", 0, 80.0f));
    l.add (num ("lim_adapt", "Limit Adaptive", 0.0f, 100.0f, 50.0f, "%", 0));
    l.add (num ("output", "Output", -12.0f, 12.0f, 0.0f, "dB", 1));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "bypass", 1 }, "Bypass", false));
    return l;
}

MasterSuiteProcessor::MasterSuiteProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "XazaMasterSuite", createLayout())
{
    bypassParam = dynamic_cast<AudioParameterBool*> (state.getParameter ("bypass"));
    engine.prepare (48000.0, 2);
    setLatencySamples (engine.latency());
}

bool MasterSuiteProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo()) return false;
    return layouts.getMainInputChannelSet() == out;
}

Params MasterSuiteProcessor::readParams() const
{
    auto v = [this] (const String& id) { return (double) state.getRawParameterValue (id)->load(); };
    auto b = [&v] (const String& id) { return v (id) > 0.5; };
    Params p;
    for (int k = 0; k < numSlots; ++k) p.slots[(size_t) k] = (int) v ("slot" + String (k + 1));
    { using namespace xaza::msu; p.on[Eq] = b ("eq_on"); p.on[Dyn] = b ("dyn_on"); p.on[Multi] = b ("mb_on"); p.on[Sat] = b ("sat_on"); p.on[xaza::msu::Image] = b ("img_on"); p.on[Limit] = b ("lim_on"); }
    const char* eg[] = { "eq_lo_g", "eq_lm_g", "eq_hm_g", "eq_hi_g" }; const char* ef[] = { "eq_lo_f", "eq_lm_f", "eq_hm_f", "eq_hi_f" };
    for (int k = 0; k < 4; ++k)
    {
        auto& band = p.eq.bands[(size_t) k];
        band.on = true; band.shape = (k == 0 || k == 3) ? xaza::tne::Shape::Shelf : xaza::tne::Shape::Bell;
        band.freq = v (ef[k]); band.gainDb = v (eg[k]); band.widthOct = 1.5;
    }
    p.eq.autoGain = b ("eq_auto");
    p.dyn.thresholdDb = v ("dyn_thr"); p.dyn.ratio = v ("dyn_ratio"); p.dyn.attackMs = v ("dyn_att"); p.dyn.releaseMs = v ("dyn_rel");
    p.dyn.autoRelease = v ("dyn_auto") * 0.01; p.dyn.makeupDb = v ("dyn_makeup"); p.dyn.mix = v ("dyn_mix") * 0.01; p.dyn.detectorRms = 1.0;
    p.multi.numBands = 3; p.multi.crossoverHz[0] = v ("mb_x1"); p.multi.crossoverHz[1] = std::max (v ("mb_x2"), 2.0 * v ("mb_x1"));
    const char* mt[] = { "mb_thr1", "mb_thr2", "mb_thr3" };
    for (int k = 0; k < 3; ++k) { auto& bd = p.multi.bands[(size_t) k]; bd.thresholdDb = v (mt[k]); bd.ratio = v ("mb_ratio"); bd.attackMs = v ("mb_att"); bd.releaseMs = v ("mb_rel"); }
    p.sat.evenDb = v ("sat_even"); p.sat.evenMix = v ("sat_evenmix") * 0.01; p.sat.oddDb = v ("sat_odd"); p.sat.oddMix = v ("sat_oddmix") * 0.01;
    const char* iw[] = { "img_w1", "img_w2", "img_w3", "img_w4" };
    for (int k = 0; k < 4; ++k) { p.image.width[(size_t) k] = v (iw[k]) * 0.01; p.image.widen[(size_t) k] = 0.0; }
    p.limit.inputDb = v ("lim_in"); p.limit.ceilingDb = v ("lim_ceil"); p.limit.releaseMs = v ("lim_rel"); p.limit.adaptive = v ("lim_adapt") * 0.01;
    p.outputDb = v ("output");
    return p;
}

void MasterSuiteProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    const int chans = jmax (1, getTotalNumOutputChannels());
    engine.prepare (sampleRate, chans);
    engine.snapParams (readParams());
    setLatencySamples (engine.latency());
    bypassDelay.prepare (chans, engine.latency() + 1);
    bypassDelay.setDelay (engine.latency());
    bypassMix.prepare (sampleRate, 0.02, bypassParam->get() ? 1.0 : 0.0);
    for (auto& d : dryScratch) d.assign ((size_t) jmax (16, samplesPerBlock), 0.0f);
}

void MasterSuiteProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    const xazaui::VisualTap::Block visualBlock (visualTap, buffer);
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples(), chans = jmin (2, buffer.getNumChannels());
    for (int c = getTotalNumInputChannels(); c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, n);
    if (n == 0) return;

    bypassMix.setTarget (bypassParam->get() ? 1.0 : 0.0);
    const bool bypassActive = bypassMix.isSmoothing() || bypassMix.getCurrent() > 0.0;

    engine.setParams (readParams());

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

const std::vector<MasterSuiteProcessor::FactoryPreset>& MasterSuiteProcessor::factoryPresets()
{
    // every preset starts from the defaults (all parameters), then overrides
    auto pr = [] (const char* name, std::vector<std::pair<juce::String, float>> over)
    {
        static const std::vector<std::pair<juce::String, float>> defaults {
            { "slot1", 1 }, { "slot2", 2 }, { "slot3", 3 }, { "slot4", 4 }, { "slot5", 5 }, { "slot6", 6 },
            { "eq_on", 1 }, { "eq_lo_g", 0 }, { "eq_lo_f", 80 }, { "eq_lm_g", 0 }, { "eq_lm_f", 400 }, { "eq_hm_g", 0 }, { "eq_hm_f", 2500 }, { "eq_hi_g", 0 }, { "eq_hi_f", 10000 }, { "eq_auto", 1 },
            { "dyn_on", 1 }, { "dyn_thr", -18 }, { "dyn_ratio", 1.5f }, { "dyn_att", 30 }, { "dyn_rel", 200 }, { "dyn_auto", 50 }, { "dyn_makeup", 0 }, { "dyn_mix", 100 },
            { "mb_on", 0 }, { "mb_x1", 150 }, { "mb_x2", 3000 }, { "mb_thr1", -20 }, { "mb_thr2", -20 }, { "mb_thr3", -20 }, { "mb_ratio", 2 }, { "mb_att", 10 }, { "mb_rel", 150 },
            { "sat_on", 0 }, { "sat_even", 0 }, { "sat_evenmix", 30 }, { "sat_odd", 0 }, { "sat_oddmix", 0 },
            { "img_on", 0 }, { "img_w1", 100 }, { "img_w2", 100 }, { "img_w3", 100 }, { "img_w4", 100 },
            { "lim_on", 1 }, { "lim_in", 0 }, { "lim_ceil", -1 }, { "lim_rel", 80 }, { "lim_adapt", 50 }, { "output", 0 } };
        auto vals = defaults;
        for (auto& [id, val] : over) for (auto& d : vals) if (d.first == id) d.second = val;
        return FactoryPreset { name, vals };
    };
    static const std::vector<FactoryPreset> presets {
        pr ("Init", {}),
        pr ("Gentle Master", { { "eq_lo_g", 1 }, { "eq_hi_g", 1.5f }, { "dyn_thr", -20 }, { "dyn_ratio", 1.5f }, { "lim_in", 2 } }),
        pr ("Streaming -1 dBTP", { { "dyn_thr", -18 }, { "dyn_ratio", 2 }, { "lim_in", 4 }, { "lim_adapt", 60 } }),
        pr ("Loud Modern", { { "eq_lo_g", 1.5f }, { "eq_hi_g", 2 }, { "dyn_thr", -16 }, { "dyn_ratio", 2.5f }, { "dyn_att", 15 }, { "mb_on", 1 }, { "mb_thr1", -24 }, { "mb_thr2", -22 }, { "mb_thr3", -26 },
                                { "sat_on", 1 }, { "sat_even", 6 }, { "sat_evenmix", 25 }, { "lim_in", 8 }, { "lim_ceil", -0.8f }, { "lim_rel", 40 }, { "lim_adapt", 80 } }),
        pr ("Warm Analog Chain", { { "slot1", 4 }, { "slot2", 1 }, { "slot3", 2 }, { "slot4", 3 }, { "sat_on", 1 }, { "sat_even", 8 }, { "sat_evenmix", 40 }, { "sat_odd", 2 }, { "sat_oddmix", 10 },
                                   { "eq_lo_g", 1 }, { "eq_hm_g", -1 }, { "dyn_ratio", 2 }, { "lim_in", 3 } }),
        pr ("Wide & Open", { { "img_on", 1 }, { "img_w1", 40 }, { "img_w2", 100 }, { "img_w3", 120 }, { "img_w4", 140 }, { "eq_hi_g", 2.5f }, { "eq_hi_f", 12000 }, { "lim_in", 3 } }),
        pr ("Tight Low End", { { "mb_on", 1 }, { "mb_x1", 120 }, { "mb_thr1", -28 }, { "mb_ratio", 3 }, { "mb_att", 20 }, { "mb_rel", 120 }, { "img_on", 1 }, { "img_w1", 0 }, { "lim_in", 3 } }),
        pr ("Glue Only", { { "eq_on", 0 }, { "dyn_thr", -24 }, { "dyn_ratio", 2 }, { "dyn_att", 30 }, { "dyn_rel", 300 }, { "dyn_makeup", 2 }, { "lim_on", 0 } }),
        pr ("Limiter Only", { { "slot1", 6 }, { "slot2", 0 }, { "slot3", 0 }, { "slot4", 0 }, { "slot5", 0 }, { "slot6", 0 }, { "lim_in", 4 } }),
    };
    return presets;
}

void MasterSuiteProcessor::applyFactoryPreset (int index)
{
    const auto& list = factoryPresets();
    if (index < 0 || index >= (int) list.size()) return;
    for (const auto& [id, value] : list[(size_t) index].values)
        if (auto* p = state.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void MasterSuiteProcessor::getStateInformation (MemoryBlock& destData)
{
    auto s = state.copyState();
    s.setProperty ("formatVersion", 1, nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, destData);
}

void MasterSuiteProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (state.state.getType()))
            state.replaceState (ValueTree::fromXml (*xml));
}

AudioProcessorEditor* MasterSuiteProcessor::createEditor() { return new MasterSuiteEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new MasterSuiteProcessor(); }
