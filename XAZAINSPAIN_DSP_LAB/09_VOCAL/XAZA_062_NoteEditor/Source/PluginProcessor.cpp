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
    auto newChoice = [&l] (const String& id, const String& name, const StringArray& items) { l.add (std::make_unique<AudioParameterChoice> (ParameterID { id, 2 }, name, items, 0)); };
    StringArray scales;
    for (int i = 0; i < tn::customScale; ++i) scales.add (tn::scaleNames()[(size_t) i]);
    newChoice ("key", "Key", { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" });
    newChoice ("scale", "Scale", scales);
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "vibrato", 2 }, "Vibrato", NormalisableRange<float> (0.0f, 200.0f, 0.1f), 100.0f,
               AudioParameterFloatAttributes().withLabel ("%").withStringFromValueFunction ([] (float v, int) { return String (v, 0) + " %"; })));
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
    auto v = [this] (const char* id) { return state.getRawParameterValue (id)->load(); };
    return { v ("centre") * 0.01f, v ("drift") * 0.01f, v ("vibrato") * 0.01f, tn::scaleMaskAbsolute ((int) v ("scale"), (int) v ("key"), 0x0fff) };
}

void NoteEditorProcessor::setParam (const String& id, float value)
{
    if (auto* p = state.getParameter (id)) { p->beginChangeGesture(); p->setValueNotifyingHost (p->convertTo0to1 (value)); p->endChangeGesture(); }
}

namespace { const char* const macroIds[4] { "centre", "drift", "key", "scale" }; }

NoteEditorProcessor::Snapshot NoteEditorProcessor::snapshot (bool withMacros) const
{
    Snapshot s { notes, withMacros, {} };
    for (size_t i = 0; i < s.macros.size(); ++i) s.macros[i] = state.getRawParameterValue (macroIds[i])->load();
    return s;
}

void NoteEditorProcessor::beginEdit (bool withMacros)
{
    undoStack.push_back (snapshot (withMacros));
    if (undoStack.size() > 100) undoStack.erase (undoStack.begin());
    redoStack.clear();
}

void NoteEditorProcessor::swapHistory (std::vector<Snapshot>& from, std::vector<Snapshot>& to)
{
    if (from.empty() || isRecording()) return;
    const auto s = from.back();
    from.pop_back();
    to.push_back (snapshot (s.withMacros));
    notes = s.notes;
    if (s.withMacros) for (size_t i = 0; i < s.macros.size(); ++i) setParam (macroIds[i], s.macros[i]);
    dirty = true;
}

void NoteEditorProcessor::fixTake()
{
    if (notes.empty()) return;
    beginEdit (true);
    if (const auto k = tn::estimateKey (notes); k.key >= 0 && macros().scale == 0x0fff)
    {
        setParam ("key", (float) k.key);
        setParam ("scale", (float) k.scale);
    }
    setParam ("centre", 100.0f);
    setParam ("drift", 40.0f);
    for (auto& n : notes) n.ok = false;
    dirty = true;
}

int NoteEditorProcessor::notesToCheck() const
{
    const auto m = macros();
    return (int) std::count_if (notes.begin(), notes.end(), [&m] (const tn::Note& n) { return tn::needsCheck (n, m); });
}

bool NoteEditorProcessor::writeMidi (const File& file) const
{
    if (notes.empty()) return false;
    constexpr int ticks = 960;
    const double tempo = jlimit (20.0, 999.0, bpm.load()), perSecond = tempo / 60.0;
    const double bar = jmax (1, beatsPerBar.load());
    const auto beatOf = [&] (int frame) { return beatAtZero.load() + perSecond * frame / tn::GraphTrack::framesPerSecond; };
    const double origin = std::floor (beatOf (notes.front().start) / bar) * bar;
    const auto m = macros();
    MidiMessageSequence seq;
    seq.addEvent (MidiMessage::tempoMetaEvent (roundToInt (60.0e6 / tempo)));
    seq.addEvent (MidiMessage::textMetaEvent (3, "XAZA Note Editor"));
    for (const auto& n : notes)
    {
        const int pitch = jlimit (0, 127, roundToInt (tn::nearestInScale (tn::finalCenter (n, m), n.isMoved() ? (uint16_t) 0x0fff : m.scale)));
        const double on = std::round ((beatOf (n.start) - origin) * ticks), off = std::round ((beatOf (n.end) - origin) * ticks);
        seq.addEvent (MidiMessage::noteOn (1, pitch, (uint8) 100), on);
        seq.addEvent (MidiMessage::noteOff (1, pitch), jmax (on + 1.0, off));
    }
    seq.updateMatchedPairs();
    MidiFile mf;
    mf.setTicksPerQuarterNote (ticks);
    mf.addTrack (seq);
    file.deleteFile();
    FileOutputStream os (file);
    return os.openedOk() && mf.writeTo (os);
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
    beforeRecording.clear(); undoStack.clear(); redoStack.clear();   // the edits belong to the take
    dirty = true;
}

void NoteEditorProcessor::timerCallback()
{
    const bool rec = isRecording();
    if (rec && ! wasRecording) { beforeRecording = notes; undoStack.clear(); redoStack.clear(); }
    if ((rec && ++ticksSinceSegment >= 5) || (wasRecording && ! rec))              // live view while recording, and once at the end
    {
        ticksSinceSegment = 0;
        if (engine.lastCaptured >= engine.firstCaptured)
        {
            notes = tn::replaceRange (beforeRecording, tn::segmentNotes (engine.graph), engine.firstCaptured, engine.lastCaptured);
            dirty = true;
        }
    }
    wasRecording = rec;
    const auto m = macros();
    if (dirty || ! exactlyEqual (m.centre, lastMacros.centre) || ! exactlyEqual (m.drift, lastMacros.drift)
        || ! exactlyEqual (m.vibrato, lastMacros.vibrato) || m.scale != lastMacros.scale)
    {
        if (! rec) tn::applyEdits (engine.graph, notes, m);
        lastMacros = m;
        dirty = false;
    }
}

void NoteEditorProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.tune.settings.inputType = (int) state.getRawParameterValue ("inputType")->load();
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
            if (auto b = pos->getBpm()) bpm = *b;
            if (auto q = pos->getPpqPosition()) beatAtZero = *q - secs * bpm.load() / 60.0;
            if (auto ts = pos->getTimeSignature()) beatsPerBar = jmax (1, ts->numerator * 4 / jmax (1, ts->denominator));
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
    auto& s = engine.tune.settings;
    const bool recording = v ("record") > 0.5f;
    if (recording && ! engine.capture) engine.startCapture();
    engine.capture = recording;
    s.inputType = (int) v ("inputType");
    s.formantSemis = engine.capture ? 0.0f : v ("formant"); s.throat = engine.capture ? 1.0f : v ("throat") * 0.01f; s.formantPreserve = v ("formantPreserve") > 0.5f;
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
            if (n.ok) e->setAttribute ("ok", 1);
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
                                   (float) e->getDoubleAttribute ("shift"), (float) e->getDoubleAttribute ("drift", -1.0), false, e->getIntAttribute ("ok") != 0 });
            xml->removeChildElement (ns, true);
        }
        notes = saved.empty() ? tn::segmentNotes (engine.graph) : saved;   // the cuts are the user's too
        undoStack.clear(); redoStack.clear();
        dirty = true;
        timerCallback();
        if (xml->hasTagName (state.state.getType()))
            state.replaceState (ValueTree::fromXml (*xml));
    }
}

AudioProcessorEditor* NoteEditorProcessor::createEditor() { return new NoteEditorEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new NoteEditorProcessor(); }
