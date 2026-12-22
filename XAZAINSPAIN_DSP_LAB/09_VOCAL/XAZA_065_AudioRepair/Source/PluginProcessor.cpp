#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;
namespace rp = xaza::rep;

AudioProcessorValueTreeState::ParameterLayout AudioRepairProcessor::createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout l;
    auto num = [] (const String& id, const String& name, NormalisableRange<float> r, float def, const String& unit, int decimals)
    {
        return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def,
                   AudioParameterFloatAttributes().withLabel (unit)
                       .withStringFromValueFunction ([unit, decimals] (float v, int) { return String (v, decimals) + (unit.isEmpty() ? "" : " " + unit); }));
    };
    auto onOff = [] (const String& id, const String& name, bool def) { return std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def); };
    l.add (onOff ("declip", "De-clip", false));
    l.add (num ("clipLevel", "Clip Level", NormalisableRange<float> (-12.0f, 0.0f, 0.1f), -0.3f, "dBFS", 1));
    l.add (onOff ("declick", "De-click", false));
    l.add (num ("clickSens", "Click Sensitivity", NormalisableRange<float> (0.0f, 100.0f, 1.0f), 50.0f, "%", 0));
    l.add (onOff ("dehum", "De-hum", false));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "humFreq", 1 }, "Hum Frequency", StringArray { "50 Hz", "60 Hz" }, 0));
    l.add (std::make_unique<AudioParameterInt> (ParameterID { "humHarm", 1 }, "Hum Harmonics", 1, 8, 6));
    l.add (onOff ("denoise", "De-noise", false));
    l.add (num ("reduction", "Reduction", NormalisableRange<float> (0.0f, 40.0f, 0.1f), 12.0f, "dB", 1));
    l.add (num ("noiseSens", "Noise Threshold", NormalisableRange<float> (-10.0f, 10.0f, 0.1f), 0.0f, "dB", 1));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "noiseMode", 1 }, "Noise Mode", StringArray { "Learned", "Adaptive" }, 0));
    l.add (onOff ("learn", "Learn Noise", false));
    l.add (onOff ("listen", "Listen Removed", false));
    l.add (num ("output", "Output", NormalisableRange<float> (-18.0f, 12.0f, 0.01f), 0.0f, "dB", 1));
    l.add (onOff ("bypass", "Bypass", false));
    return l;
}

AudioRepairProcessor::AudioRepairProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "XazaAudioRepair", createLayout())
{
    bypassParam = dynamic_cast<AudioParameterBool*> (state.getParameter ("bypass"));
    engine.prepare (48000.0, 2);
    setLatencySamples (engine.getLatency());
}

bool AudioRepairProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo()) return false;
    return layouts.getMainInputChannelSet() == out;
}

rp::Settings AudioRepairProcessor::settings() const
{
    auto v = [this] (const char* id) { return state.getRawParameterValue (id)->load(); };
    rp::Settings s;
    s.declip = v ("declip") > 0.5f; s.clipLevelDb = v ("clipLevel");
    s.declick = v ("declick") > 0.5f; s.clickSensitivity = v ("clickSens");
    s.dehum = v ("dehum") > 0.5f; s.humHz = v ("humFreq") > 0.5f ? 60.0f : 50.0f; s.humHarmonics = (int) v ("humHarm");
    s.denoise = v ("denoise") > 0.5f; s.reductionDb = v ("reduction"); s.noiseSensitivityDb = v ("noiseSens");
    s.adaptive = v ("noiseMode") > 0.5f; s.learn = v ("learn") > 0.5f;
    s.listenRemoved = v ("listen") > 0.5f;
    return s;
}

void AudioRepairProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    preparedRate = sampleRate;
    // keep a learned profile across re-preparation at the same rate (its bin count depends on the rate)
    std::vector<double> keep[2];
    const bool sameRate = engine.hasProfile() && exactlyEqual (engine.sampleRate(), sampleRate);
    if (sameRate) for (int c = 0; c < 2; ++c) keep[c] = engine.profile (c);
    engine.prepare (sampleRate, jmax (1, getMainBusNumOutputChannels()));
    if (sameRate) for (int c = 0; c < 2; ++c) engine.setProfile (c, keep[c]);
    setLatencySamples (engine.getLatency());
    bypassDelay.prepare (2, engine.getLatency() + 8);
    bypassDelay.setDelay (engine.getLatency());
    bypassMix.prepare (sampleRate, 0.02, bypassParam->get() ? 1.0 : 0.0);
    outGain.prepare (sampleRate, 0.02, xaza::dsp::dbToGain (state.getRawParameterValue ("output")->load()));
    for (auto& d : dryScratch) d.assign ((size_t) jmax (16, samplesPerBlock), 0.0f);
}

void AudioRepairProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    const xazaui::VisualTap::Block visualBlock (visualTap, buffer);
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int chans = jmin (2, getTotalNumOutputChannels(), buffer.getNumChannels());
    if (n == 0 || chans == 0) return;

    if (clearRequest.exchange (false)) engine.clearProfile();
    if (counterReset.exchange (false)) { engine.clicksFixed = 0; engine.clipsFixed = 0; }
    if (profilePending.load())
    {
        const SpinLock::ScopedTryLockType lock (profileLock);
        if (lock.isLocked())
        {
            for (int c = 0; c < 2; ++c) engine.setProfile (c, pendingProfile[c]);
            profilePending = false;
        }
    }

    float pk = 0.0f;
    for (int c = 0; c < chans; ++c) pk = jmax (pk, buffer.getMagnitude (c, 0, n));
    inPeak = jmax (Decibels::gainToDecibels (pk, -120.0f), inPeak.load() - 1.5f);

    bypassMix.setTarget (bypassParam->get() ? 1.0 : 0.0);
    const bool bypassActive = bypassMix.isSmoothing() || bypassMix.getCurrent() > 0.0;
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

    float* io[2] = { buffer.getWritePointer (0), chans > 1 ? buffer.getWritePointer (1) : nullptr };
    engine.process (io, chans, n, settings());

    outGain.setTarget (xaza::dsp::dbToGain (state.getRawParameterValue ("output")->load()));
    for (int i = 0; i < n; ++i)
    {
        const float g = (float) outGain.next();
        for (int c = 0; c < chans; ++c) io[c][i] *= g;
    }
    if (bypassActive)
        for (int i = 0; i < n; ++i)
        {
            const float b = (float) bypassMix.next();
            for (int c = 0; c < chans; ++c) io[c][i] += b * (dryScratch[(size_t) c][(size_t) i] - io[c][i]);
        }
    for (int c = chans; c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, n);
}

const std::vector<AudioRepairProcessor::FactoryPreset>& AudioRepairProcessor::factoryPresets()
{
    // modules on (clip, click, hum, noise), clip level, click sens, hum 50/60, harmonics, reduction, threshold, adaptive
    struct P { const char* name; float clip, click, hum, noise, clipLvl, clickS, humF, harm, red, thr, ad; };
    static const P list[] = {
        { "Init",             0, 0, 0, 0,  -0.3f, 50, 0, 6, 12,  0, 0 },
        { "Vinyl Clean",      0, 1, 0, 1,  -0.3f, 65, 0, 6, 10,  0, 1 },
        { "Hum 50 Hz",        0, 0, 1, 0,  -0.3f, 50, 0, 8, 12,  0, 0 },
        { "Hum 60 Hz",        0, 0, 1, 0,  -0.3f, 50, 1, 8, 12,  0, 0 },
        { "Dialogue Hiss",    0, 0, 0, 1,  -0.3f, 50, 0, 6, 14,  2, 0 },
        { "Room Tone Adaptive",0, 0, 0, 1, -0.3f, 50, 0, 6,  9,  0, 1 },
        { "Clipped Recording",1, 0, 0, 0,  -0.5f, 50, 0, 6, 12,  0, 0 },
        { "Full Restore",     1, 1, 1, 1,  -0.3f, 50, 0, 6, 12,  0, 1 },
    };
    static const std::vector<FactoryPreset> presets = []
    {
        std::vector<FactoryPreset> v;
        for (const auto& p : list)
            v.push_back ({ p.name, { { "declip", p.clip }, { "declick", p.click }, { "dehum", p.hum }, { "denoise", p.noise },
                                     { "clipLevel", p.clipLvl }, { "clickSens", p.clickS }, { "humFreq", p.humF }, { "humHarm", p.harm },
                                     { "reduction", p.red }, { "noiseSens", p.thr }, { "noiseMode", p.ad }, { "learn", 0.0f }, { "listen", 0.0f } } });
        return v;
    }();
    return presets;
}

void AudioRepairProcessor::applyFactoryPreset (int index)
{
    const auto& list = factoryPresets();
    if (index < 0 || index >= (int) list.size()) return;
    for (const auto& [id, value] : list[(size_t) index].values)
        if (auto* p = state.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void AudioRepairProcessor::getStateInformation (MemoryBlock& destData)
{
    auto s = state.copyState();
    s.setProperty ("formatVersion", 1, nullptr);
    if (auto xml = s.createXml())
    {
        if (engine.hasProfile())
        {
            auto* t = xml->createNewChildElement ("NOISEPROFILE");
            t->setAttribute ("rate", engine.sampleRate());
            for (int c = 0; c < 2; ++c)
            {
                const auto& p = engine.profile (c);   // read while the audio thread may update it while learning: values only
                t->setAttribute ("ch" + String (c), MemoryBlock (p.data(), p.size() * sizeof (double)).toBase64Encoding());
            }
        }
        copyXmlToBinary (*xml, destData);
    }
}

void AudioRepairProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        if (auto* t = xml->getChildByName ("NOISEPROFILE"))
        {
            std::vector<double> p[2];
            bool ok = exactlyEqual (t->getDoubleAttribute ("rate"), engine.sampleRate());
            for (int c = 0; c < 2 && ok; ++c)
            {
                MemoryBlock mb;
                ok = mb.fromBase64Encoding (t->getStringAttribute ("ch" + String (c))) && mb.getSize() == (size_t) engine.numBins() * sizeof (double);
                if (ok) { p[c].resize ((size_t) engine.numBins()); std::memcpy (p[c].data(), mb.getData(), mb.getSize()); }
            }
            if (ok)
            {
                const SpinLock::ScopedLockType lock (profileLock);
                pendingProfile[0] = std::move (p[0]); pendingProfile[1] = std::move (p[1]);
                profilePending = true;
            }
            xml->removeChildElement (t, true);
        }
        if (xml->hasTagName (state.state.getType()))
            state.replaceState (ValueTree::fromXml (*xml));
    }
}

AudioProcessorEditor* AudioRepairProcessor::createEditor() { return new AudioRepairEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new AudioRepairProcessor(); }
