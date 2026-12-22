#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;
namespace tn = xaza::ned;

AudioProcessorValueTreeState::ParameterLayout NoteEditorProcessor::createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout l;
    auto num = [] (const String& id, const String& name, NormalisableRange<float> r, float def, const String& unit, int decimals)
    {
        return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def,
                   AudioParameterFloatAttributes().withLabel (unit)
                       .withStringFromValueFunction ([unit, decimals] (float v, int) { return String (v, decimals) + (unit.isEmpty() ? "" : " " + unit); }));
    };
    StringArray types;
    for (const auto& t : tn::inputTypes) types.add (t.name);
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "inputType", 1 }, "Input Type", types, 1));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "record", 1 }, "Record", false));
    l.add (num ("centre", "Pitch Centre", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 0.0f, "%", 0));
    l.add (num ("drift", "Pitch Drift", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 0.0f, "%", 0));
    l.add (num ("formant", "Formant", NormalisableRange<float> (-12.0f, 12.0f, 0.01f), 0.0f, "st", 1));
    l.add (num ("throat", "Throat", NormalisableRange<float> (50.0f, 180.0f, 0.1f), 100.0f, "%", 0));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "formantPreserve", 1 }, "Formant Lock", true));
    l.add (num ("mix", "Mix", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f, "%", 0));
    l.add (num ("output", "Output", NormalisableRange<float> (-18.0f, 12.0f, 0.01f), 0.0f, "dB", 1));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "bypass", 1 }, "Bypass", false));
    return l;
}

NoteEditorProcessor::NoteEditorProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "XazaNoteEditor", createLayout())
{
    bypassParam = dynamic_cast<AudioParameterBool*> (state.getParameter ("bypass"));
    engine.settings.mode = 1;
    startTimerHz (10);
}

NoteEditorProcessor::~NoteEditorProcessor() { stopTimer(); }

bool NoteEditorProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo()) return false;
    return layouts.getMainInputChannelSet() == out;
}

tn::Macros NoteEditorProcessor::macros() const
{
    return { state.getRawParameterValue ("centre")->load() * 0.01f, state.getRawParameterValue ("drift")->load() * 0.01f };
}

void NoteEditorProcessor::redetect()
{
    auto fresh = tn::segmentNotes (engine.graph);
    tn::carryEdits (notes, fresh);
    notes = std::move (fresh);
    dirty = true;
}

void NoteEditorProcessor::clearTake()
{
    engine.graph.clearAll();
    notes.clear();
    dirty = true;
}

void NoteEditorProcessor::timerCallback()
{
    const bool rec = isRecording();
    if (rec && ++ticksSinceSegment >= 5) { ticksSinceSegment = 0; redetect(); }   // live view while recording
    if (wasRecording && ! rec) redetect();                                         // take finished
    wasRecording = rec;
    const auto m = macros();
    if (dirty || ! exactlyEqual (m.centre, lastMacros.centre) || ! exactlyEqual (m.drift, lastMacros.drift))
    {
        if (! rec) tn::applyEdits (engine.graph, notes, m);
        lastMacros = m;
        dirty = false;
    }
}

void NoteEditorProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.settings.inputType = (int) state.getRawParameterValue ("inputType")->load();
    engine.prepare (sampleRate, jmax (1, getTotalNumOutputChannels()));
    currentLatency = engine.getLatency();
    setLatencySamples (currentLatency);
    bypassDelay.prepare (2, 2 * (int) std::ceil (sampleRate / tn::lowestDetectableHz) + 8);
    bypassDelay.setDelay (currentLatency);
    bypassMix.prepare (sampleRate, 0.02, bypassParam->get() ? 1.0 : 0.0);
    mixSmooth.prepare (sampleRate, 0.02, state.getRawParameterValue ("mix")->load() * 0.01);
    outGain.prepare (sampleRate, 0.02, xaza::dsp::dbToGain (state.getRawParameterValue ("output")->load()));
    for (auto& d : dryScratch) d.assign ((size_t) jmax (16, samplesPerBlock), 0.0f);
}

void NoteEditorProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    const xazaui::VisualTap::Block visualBlock (visualTap, buffer);
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples(), chans = jmin (2, buffer.getNumChannels());
    for (int c = getTotalNumInputChannels(); c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, n);
    if (n == 0) return;

    bool isPlaying = false; double secs = 0.0;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            isPlaying = pos->getIsPlaying();
            if (auto t = pos->getTimeInSeconds()) secs = *t;
            else if (auto s = pos->getTimeInSamples()) secs = (double) *s / getSampleRate();
        }
    playing = isPlaying; playhead = secs;
    engine.setHostPosition (isPlaying, secs);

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

    auto v = [this] (const char* id) { return state.getRawParameterValue (id)->load(); };
    auto& s = engine.settings;
    s.mode = 1; s.inputType = (int) v ("inputType"); s.capture = v ("record") > 0.5f;
    s.formantSemis = v ("formant"); s.throat = v ("throat") * 0.01f; s.formantPreserve = v ("formantPreserve") > 0.5f;
    mixSmooth.setTarget (v ("mix") * 0.01);
    const float m0 = (float) mixSmooth.getCurrent();
    for (int i = 0; i < n; ++i) mixSmooth.next();
    float* ptrs[2] = { buffer.getWritePointer (0), chans > 1 ? buffer.getWritePointer (1) : nullptr };
    engine.process (ptrs, chans, n, m0, (float) mixSmooth.getCurrent());
    if (engine.getLatency() != currentLatency)
    {
        currentLatency = engine.getLatency();
        bypassDelay.setDelay (currentLatency);
        setLatencySamples (currentLatency);
    }
    { int s1, n1, s2, n2; engine.fifo.prepareToRead (tn::TuneEngine::fifoSize, s1, n1, s2, n2); engine.fifo.finishedRead (n1 + n2); }   // display frames unused here
    outGain.setTarget (xaza::dsp::dbToGain (v ("output")));
    for (int i = 0; i < n; ++i)
    {
        const float g = (float) outGain.next();
        for (int c = 0; c < chans; ++c) ptrs[c][i] *= g;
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

const std::vector<NoteEditorProcessor::FactoryPreset>& NoteEditorProcessor::factoryPresets()
{
    // pitch centre %, pitch drift %, formant st (note moves are part of the take, not of the presets)
    struct P { const char* name; float ce, dr, fo; };
    static const P list[] = {
        { "Init",            0,   0,  0 },
        { "Light Touch",    30,  20,  0 },
        { "Natural",        50,  40,  0 },
        { "Tight",          80,  60,  0 },
        { "Full Correction",100, 100, 0 },
        { "Centre Only",    100,  0,  0 },
        { "Straight Notes",   0, 100, 0 },
        { "Darker Voice",     0,  0, -2 },
    };
    static const std::vector<FactoryPreset> presets = []
    {
        std::vector<FactoryPreset> v;
        for (const auto& p : list) v.push_back ({ p.name, { { "centre", p.ce }, { "drift", p.dr }, { "formant", p.fo } } });
        return v;
    }();
    return presets;
}

void NoteEditorProcessor::applyFactoryPreset (int index)
{
    const auto& list = factoryPresets();
    if (index < 0 || index >= (int) list.size()) return;
    for (const auto& [id, value] : list[(size_t) index].values)
        if (auto* p = state.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void NoteEditorProcessor::getStateInformation (MemoryBlock& destData)
{
    auto s = state.copyState();
    s.setProperty ("formatVersion", 1, nullptr);
    if (auto xml = s.createXml())
    {
        const auto blk = engine.graph.toBlock();
        xml->createNewChildElement ("TAKE")->setAttribute ("data", MemoryBlock (blk.data(), blk.size()).toBase64Encoding());
        auto* ns = xml->createNewChildElement ("NOTES");
        for (const auto& n : notes)
        {
            auto* e = ns->createNewChildElement ("N");
            e->setAttribute ("start", n.start); e->setAttribute ("end", n.end);
            e->setAttribute ("center", (double) n.center); e->setAttribute ("shift", (double) n.shift); e->setAttribute ("drift", (double) n.drift);
        }
        copyXmlToBinary (*xml, destData);
    }
}

void NoteEditorProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        if (auto* t = xml->getChildByName ("TAKE"))
        {
            MemoryBlock mb;
            if (mb.fromBase64Encoding (t->getStringAttribute ("data"))) engine.graph.fromBlock (mb.getData(), mb.getSize());
            xml->removeChildElement (t, true);
        }
        std::vector<tn::Note> saved;
        if (auto* ns = xml->getChildByName ("NOTES"))
        {
            for (auto* e : ns->getChildIterator())
                saved.push_back ({ e->getIntAttribute ("start"), e->getIntAttribute ("end"), (float) e->getDoubleAttribute ("center"),
                                   (float) e->getDoubleAttribute ("shift"), (float) e->getDoubleAttribute ("drift", -1.0) });
            xml->removeChildElement (ns, true);
        }
        notes = tn::segmentNotes (engine.graph);
        tn::carryEdits (saved, notes);
        dirty = true;
        timerCallback();
        if (xml->hasTagName (state.state.getType()))
            state.replaceState (ValueTree::fromXml (*xml));
    }
}

AudioProcessorEditor* NoteEditorProcessor::createEditor() { return new NoteEditorEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new NoteEditorProcessor(); }
