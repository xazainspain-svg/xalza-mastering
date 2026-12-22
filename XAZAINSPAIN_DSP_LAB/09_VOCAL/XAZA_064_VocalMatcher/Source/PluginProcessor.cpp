#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;
namespace va = xaza::vmt;

AudioProcessorValueTreeState::ParameterLayout VocalMatcherProcessor::createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout l;
    auto num = [] (const String& id, const String& name, NormalisableRange<float> r, float def, const String& unit, int decimals)
    {
        return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def,
                   AudioParameterFloatAttributes().withLabel (unit)
                       .withStringFromValueFunction ([unit, decimals] (float v, int) { return String (v, decimals) + (unit.isEmpty() ? "" : " " + unit); }));
    };
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "capture", 1 }, "Capture", false));
    l.add (num ("amount", "Timing", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f, "%", 0));
    l.add (num ("pitch", "Pitch", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f, "%", 0));
    l.add (num ("detail", "Pitch Detail", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 50.0f, "%", 0));
    l.add (num ("level", "Level", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 0.0f, "%", 0));
    NormalisableRange<float> sm (5.0f, 200.0f, 1.0f); sm.setSkewForCentre (40.0f);
    l.add (num ("smoothing", "Smoothing", sm, 20.0f, "ms", 0));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "maxShift", 1 }, "Max Shift", StringArray { "125 ms", "250 ms", "500 ms" }, 1));
    l.add (num ("output", "Output", NormalisableRange<float> (-18.0f, 12.0f, 0.01f), 0.0f, "dB", 1));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "bypass", 1 }, "Bypass", false));
    return l;
}

VocalMatcherProcessor::VocalMatcherProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)
                                       .withInput ("Guide", AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "XazaVocalMatcher", createLayout())
{
    bypassParam = dynamic_cast<AudioParameterBool*> (state.getParameter ("bypass"));
    engine.prepare (48000.0, 2, 250.0);
    startTimerHz (10);
}

VocalMatcherProcessor::~VocalMatcherProcessor() { stopTimer(); }

bool VocalMatcherProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo()) return false;
    if (layouts.getMainInputChannelSet() != out) return false;
    if (layouts.inputBuses.size() > 1)
    {
        const auto sc = layouts.getChannelSet (true, 1);
        if (! sc.isDisabled() && sc != AudioChannelSet::mono() && sc != AudioChannelSet::stereo()) return false;
    }
    return true;
}

va::AlignSettings VocalMatcherProcessor::settings() const
{
    va::AlignSettings s;
    const int shiftIdx = (int) state.getRawParameterValue ("maxShift")->load();
    s.maxShiftFrames = (int) std::lround (va::kMaxShiftChoicesMs[jlimit (0, 2, shiftIdx)] * 0.001 * va::kFps);
    s.smoothMs = state.getRawParameterValue ("smoothing")->load();
    s.pitchDetail = state.getRawParameterValue ("detail")->load() * 0.01f;
    return s;
}

void VocalMatcherProcessor::clearTake()
{
    engine.clearMap();
    engine.capture.clear();
    alignment = {};
}

void VocalMatcherProcessor::timerCallback()
{
    const bool cap = isCapturing();
    if (wasCapturing && ! cap) dirty = true;                       // take finished
    wasCapturing = cap;
    const auto s = settings();
    if (! exactlyEqual (s.smoothMs, lastSmooth) || s.maxShiftFrames != lastShift || ! exactlyEqual (s.pitchDetail, lastDetail)) dirty = true;
    if (dirty && ! cap)
    {
        alignment = va::computeAlignment (engine.capture, s);
        engine.setMap (alignment);
        lastSmooth = s.smoothMs; lastShift = s.maxShiftFrames; lastDetail = s.pitchDetail;
        dirty = false;
    }
}

void VocalMatcherProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    preparedRate = sampleRate;
    const int shiftIdx = jlimit (0, 2, (int) state.getRawParameterValue ("maxShift")->load());
    engine.prepare (sampleRate, jmax (1, getMainBusNumOutputChannels()), va::kMaxShiftChoicesMs[shiftIdx]);
    engine.setMap (alignment);
    currentShift = shiftIdx;
    setLatencySamples (engine.getLatency());
    bypassDelay.prepare (2, (int) std::ceil (sampleRate * 0.6) + 8192);
    bypassDelay.setDelay (engine.getLatency());
    bypassMix.prepare (sampleRate, 0.02, bypassParam->get() ? 1.0 : 0.0);
    outGain.prepare (sampleRate, 0.02, xaza::dsp::dbToGain (state.getRawParameterValue ("output")->load()));
    for (auto& d : dryScratch) d.assign ((size_t) jmax (16, samplesPerBlock), 0.0f);
}

void VocalMatcherProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    const xazaui::VisualTap::Block visualBlock (visualTap, buffer);
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    auto main = getBusBuffer (buffer, false, 0);
    const int chans = jmin (2, main.getNumChannels());
    auto guideBus = getBusCount (true) > 1 && getBus (true, 1)->isEnabled() ? getBusBuffer (buffer, true, 1) : AudioBuffer<float>();
    const int guideChans = jmin (2, guideBus.getNumChannels());
    if (n == 0 || chans == 0) return;

    bool isPlaying = false; double secs = 0.0;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            isPlaying = pos->getIsPlaying();
            if (auto t = pos->getTimeInSeconds()) secs = *t;
            else if (auto s = pos->getTimeInSamples()) secs = (double) *s / preparedRate;
        }
    playing = isPlaying; playhead = secs;

    auto v = [this] (const char* id) { return state.getRawParameterValue (id)->load(); };
    const int shiftIdx = jlimit (0, 2, (int) v ("maxShift"));
    if (shiftIdx != currentShift)
    {
        currentShift = shiftIdx;
        engine.setMaxShift (va::kMaxShiftChoicesMs[shiftIdx]);
        engine.reset();
        bypassDelay.setDelay (engine.getLatency());
        setLatencySamples (engine.getLatency());
    }

    float gl = 0.0f;
    for (int c = 0; c < guideChans; ++c) gl = jmax (gl, guideBus.getMagnitude (c, 0, n));
    guideLevel = jmax (gl, guideLevel.load() * 0.9f);

    bypassMix.setTarget (bypassParam->get() ? 1.0 : 0.0);
    const bool bypassActive = bypassMix.isSmoothing() || bypassMix.getCurrent() > 0.0;
    if (bypassActive && (int) dryScratch[0].size() < n)
        for (auto& d : dryScratch) d.resize ((size_t) n);   // only if the host exceeds the announced block size
    for (int c = 0; c < chans; ++c)
    {
        const float* src = main.getReadPointer (c);
        for (int i = 0; i < n; ++i)
        {
            const float d = bypassDelay.process (c, src[i]);
            if (bypassActive) dryScratch[(size_t) c][(size_t) i] = d;
        }
    }

    float* io[2] = { main.getWritePointer (0), chans > 1 ? main.getWritePointer (1) : nullptr };
    const float* gp[2] = { guideChans > 0 ? guideBus.getReadPointer (0) : nullptr, guideChans > 1 ? guideBus.getReadPointer (1) : nullptr };
    const int64_t hostStart = (int64_t) std::llround (secs * preparedRate);
    engine.process (io, chans, guideChans > 0 ? gp : nullptr, guideChans, n, hostStart, isPlaying, v ("capture") > 0.5f,
                    { v ("amount") * 0.01f, v ("pitch") * 0.01f, v ("level") * 0.01f });

    outGain.setTarget (xaza::dsp::dbToGain (v ("output")));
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
}

const std::vector<VocalMatcherProcessor::FactoryPreset>& VocalMatcherProcessor::factoryPresets()
{
    // timing %, pitch %, pitch detail %, level %, smoothing ms, max shift index (125 / 250 / 500 ms)
    struct P { const char* name; float ti, pi, de, le, sm, sh; };
    static const P list[] = {
        { "Init",            100, 100,  50,   0, 20, 1 },
        { "Timing Only",     100,   0,  50,   0, 20, 1 },
        { "Tight Double",    100, 100, 100,   0, 10, 0 },
        { "Natural Double",   80,  70,  20,   0, 30, 1 },
        { "Full Transfer",   100, 100, 100, 100, 20, 1 },
        { "Rap Stack",       100,   0,  50,  50,  8, 0 },
        { "Harmony Stack",   100,   0,  50,  70, 30, 1 },
        { "ADR Replace",     100, 100, 100, 100, 25, 2 },
    };
    static const std::vector<FactoryPreset> presets = []
    {
        std::vector<FactoryPreset> v;
        for (const auto& p : list) v.push_back ({ p.name, { { "amount", p.ti }, { "pitch", p.pi }, { "detail", p.de }, { "level", p.le }, { "smoothing", p.sm }, { "maxShift", p.sh } } });
        return v;
    }();
    return presets;
}

void VocalMatcherProcessor::applyFactoryPreset (int index)
{
    const auto& list = factoryPresets();
    if (index < 0 || index >= (int) list.size()) return;
    for (const auto& [id, value] : list[(size_t) index].values)
        if (auto* p = state.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void VocalMatcherProcessor::getStateInformation (MemoryBlock& destData)
{
    auto s = state.copyState();
    s.setProperty ("formatVersion", 1, nullptr);
    if (auto xml = s.createXml())
    {
        const auto& c = engine.capture;
        const int f0 = c.first.load(), f1 = c.last.load();
        if (f0 >= 0 && f1 >= f0)
        {
            const size_t a = (size_t) f0 * va::kBands, len = (size_t) (f1 - f0 + 1) * va::kBands;
            auto* t = xml->createNewChildElement ("TAKE");
            t->setAttribute ("first", f0); t->setAttribute ("last", f1);
            t->setAttribute ("guide", MemoryBlock (c.guide.data() + a, len).toBase64Encoding());
            t->setAttribute ("dub", MemoryBlock (c.dub.data() + a, len).toBase64Encoding());
            const size_t nf = (size_t) (f1 - f0 + 1);
            t->setAttribute ("guidePitch", MemoryBlock (c.guidePitch.data() + f0, nf * sizeof (float)).toBase64Encoding());
            t->setAttribute ("dubPitch", MemoryBlock (c.dubPitch.data() + f0, nf * sizeof (float)).toBase64Encoding());
        }
        copyXmlToBinary (*xml, destData);
    }
}

void VocalMatcherProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        engine.capture.clear();
        if (auto* t = xml->getChildByName ("TAKE"))
        {
            const int f0 = t->getIntAttribute ("first", -1), f1 = t->getIntAttribute ("last", -1);
            MemoryBlock g, d;
            if (f0 >= 0 && f1 >= f0 && f1 < va::kMaxFrames && g.fromBase64Encoding (t->getStringAttribute ("guide")) && d.fromBase64Encoding (t->getStringAttribute ("dub")))
            {
                const size_t a = (size_t) f0 * va::kBands, len = (size_t) (f1 - f0 + 1) * va::kBands;
                if (g.getSize() == len && d.getSize() == len)
                {
                    std::memcpy (engine.capture.guide.data() + a, g.getData(), len);
                    std::memcpy (engine.capture.dub.data() + a, d.getData(), len);
                    engine.capture.first = f0; engine.capture.last = f1;
                    MemoryBlock gp, dp;
                    const size_t nf = (size_t) (f1 - f0 + 1) * sizeof (float);
                    if (gp.fromBase64Encoding (t->getStringAttribute ("guidePitch")) && dp.fromBase64Encoding (t->getStringAttribute ("dubPitch"))
                        && gp.getSize() == nf && dp.getSize() == nf)
                    {
                        std::memcpy (engine.capture.guidePitch.data() + f0, gp.getData(), nf);
                        std::memcpy (engine.capture.dubPitch.data() + f0, dp.getData(), nf);
                    }
                }
            }
            xml->removeChildElement (t, true);
        }
        if (xml->hasTagName (state.state.getType()))
            state.replaceState (ValueTree::fromXml (*xml));
        dirty = true;
        timerCallback();
    }
}

AudioProcessorEditor* VocalMatcherProcessor::createEditor() { return new VocalMatcherEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new VocalMatcherProcessor(); }
