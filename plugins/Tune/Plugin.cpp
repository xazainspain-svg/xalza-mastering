// XAZA TUNE: real-time vocal pitch correction with a graphical note editor.
#include <JuceHeader.h>
#include "TuneDsp.h"
using namespace xalza;
namespace tn = xaza::tune;

static const juce::StringArray& noteNames()
{
    static const juce::StringArray n { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    return n;
}
static juce::String midiName (float m)
{
    const auto r = (int) std::round (m);
    return noteNames()[((r % 12) + 12) % 12] + juce::String (r / 12 - 1);
}

class TunePlugin : public PluginBase, private juce::Timer
{
public:
    TunePlugin() : PluginBase (layout(), false)   // PSOLA keeps the level; auto gain would follow the vibrato
    {
        for (int i = 0; i < 12; ++i) noteParams[(size_t) i] = state.getRawParameterValue ("n" + juce::String (i));
        startTimerHz (15);
    }
    ~TunePlugin() override { stopTimer(); }

    static juce::AudioProcessorValueTreeState::ParameterLayout layout()
    {
        juce::AudioProcessorValueTreeState::ParameterLayout l;
        juce::StringArray types;
        for (auto& t : tn::inputTypes) types.add (t.name);
        l.add (choiceParam ("mode", "Mode", { "Auto", "Graph" }, 0));
        l.add (choiceParam ("inputType", "Input Type", types, 1));
        l.add (choiceParam ("key", "Key", noteNames(), 0));
        l.add (choiceParam ("scale", "Scale", tn::scaleNames(), 0));
        l.add (choiceParam ("midiMode", "MIDI", { "Off", "Target Notes", "Target Exact" }, 0));
        l.add (boolParam ("learn", "Learn", false));
        l.add (floatParam ("a4", "Reference A4", 415.0f, 466.0f, 440.0f, "Hz", 1));
        l.add (floatParam ("retune", "Retune", 0.0f, 400.0f, 20.0f, "ms", 0, 40.0f));
        l.add (floatParam ("humanize", "Humanize", 0.0f, 100.0f, 0.0f, "%", 0));
        l.add (floatParam ("flex", "Flex", 0.0f, 100.0f, 0.0f, "%", 0));
        l.add (floatParam ("tracking", "Tracking", 0.0f, 100.0f, 50.0f, "%", 0));
        l.add (boolParam ("hard", "Hard Tune", false));
        l.add (floatParam ("natVib", "Nat. Vib", 0.0f, 300.0f, 100.0f, "%", 0));
        l.add (choiceParam ("vibShape", "Vib Shape", { "Sine", "Triangle", "Square", "Saw" }, 0));
        l.add (floatParam ("vibRate", "Vib Rate", 0.5f, 10.0f, 5.5f, "Hz", 2, 4.0f));
        l.add (floatParam ("vibDepth", "Vib Depth", 0.0f, 100.0f, 0.0f, "ct", 0));
        l.add (floatParam ("vibDelay", "Vib Delay", 0.0f, 2000.0f, 300.0f, "ms", 0, 400.0f));
        l.add (floatParam ("vibOnset", "Vib Onset", 0.0f, 2000.0f, 400.0f, "ms", 0, 400.0f));
        l.add (floatParam ("vibVar", "Variation", 0.0f, 100.0f, 0.0f, "%", 0));
        l.add (floatParam ("vibAmp", "Amp Mod", 0.0f, 100.0f, 0.0f, "%", 0));
        l.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "transpose", 1 }, "Transpose",
                   juce::NormalisableRange<float> (-24.0f, 24.0f, 1.0f), 0.0f,
                   juce::AudioParameterFloatAttributes().withLabel ("st").withStringFromValueFunction (
                       [] (float v, int) { return (v > 0 ? "+" : "") + juce::String ((int) std::round (v)) + " st"; })));
        l.add (floatParam ("fine", "Fine", -100.0f, 100.0f, 0.0f, "ct", 0));
        l.add (floatParam ("formant", "Formant", -12.0f, 12.0f, 0.0f, "st", 1));
        l.add (floatParam ("throat", "Throat", 50.0f, 180.0f, 100.0f, "%", 0));
        l.add (boolParam ("formantPreserve", "Fmt Lock", true));
        l.add (boolParam ("capture", "Capture", false));
        l.add (floatParam ("straighten", "Straighten", 0.0f, 100.0f, 0.0f, "%", 0));
        l.add (floatParam ("mix", "Mix", 0.0f, 100.0f, 100.0f, "%", 0));
        l.add (floatParam ("output", "Output", -18.0f, 12.0f, 0.0f, "dB", 1));
        for (int i = 0; i < 12; ++i)
            l.add (boolParam ("n" + juce::String (i), "Note " + noteNames()[i], true));
        return l;
    }

    bool acceptsMidi() const override { return true; }

    void prepareDsp (double sr, int, int ch) override
    {
        engine.settings.inputType = choice ("inputType");
        engine.prepare (sr, ch);
        setLatencySamples (engine.getLatency());
        mixSmooth.reset (sr, 0.03);
        mixSmooth.setCurrentAndTargetValue (param ("mix") * 0.01f);
        outSmooth.reset (sr, 0.03);
        outSmooth.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (param ("output")));
    }

    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) override
    {
        for (const auto meta : midi)
        {
            const auto m = meta.getMessage();
            if (m.isNoteOn())
            {
                engine.held[(size_t) m.getNoteNumber()] = true;
                if (flag ("learn")) learnedMask.fetch_or ((uint16_t) (1u << (m.getNoteNumber() % 12)));
            }
            else if (m.isNoteOff())
                engine.held[(size_t) m.getNoteNumber()] = false;
            else if (m.isAllNotesOff() || m.isAllSoundOff())
                engine.held.fill (false);
        }
        bool playing = false;
        double secs = 0.0;
        if (auto* ph = getPlayHead())
            if (auto pos = ph->getPosition())
            {
                playing = pos->getIsPlaying();
                if (auto t = pos->getTimeInSeconds()) secs = *t;
                else if (auto s = pos->getTimeInSamples()) secs = (double) *s / getSampleRate();
            }
        hostPlaying = playing;
        hostSeconds = secs;
        engine.setHostPosition (playing, secs);
        PluginBase::processBlock (buffer, midi);
    }

    void processDsp (juce::AudioBuffer<float>& buffer) override
    {
        auto& s = engine.settings;
        s.mode = choice ("mode");
        s.inputType = choice ("inputType");
        s.key = choice ("key");
        s.scale = choice ("scale");
        s.midiMode = choice ("midiMode");
        s.a4 = param ("a4");
        s.retuneMs = param ("retune");
        s.humanize = param ("humanize") * 0.01f;
        s.flex = param ("flex") * 0.01f;
        s.tracking = param ("tracking") * 0.01f;
        s.hardTune = flag ("hard");
        s.naturalVib = param ("natVib") * 0.01f;
        s.vibShape = choice ("vibShape");
        s.vibRate = param ("vibRate");
        s.vibDepthCents = param ("vibDepth");
        s.vibDelayMs = param ("vibDelay");
        s.vibOnsetMs = param ("vibOnset");
        s.vibVariation = param ("vibVar") * 0.01f;
        s.vibAmp = param ("vibAmp") * 0.01f;
        s.transpose = param ("transpose");
        s.fineCents = param ("fine");
        s.formantSemis = param ("formant");
        s.throat = param ("throat") * 0.01f;
        s.formantPreserve = flag ("formantPreserve");
        s.capture = flag ("capture");
        s.straighten = param ("straighten") * 0.01f;
        uint16_t mask = 0;
        for (int i = 0; i < 12; ++i)
            if (noteParams[(size_t) i]->load() > 0.5f) mask |= (uint16_t) (1u << i);
        s.customMask = mask;

        const auto n = buffer.getNumSamples();
        mixSmooth.setTargetValue (param ("mix") * 0.01f);
        const auto m0 = mixSmooth.getCurrentValue();
        mixSmooth.skip (n);
        engine.process (buffer.getArrayOfWritePointers(), buffer.getNumChannels(), n, m0, mixSmooth.getCurrentValue());
        if (engine.getLatency() != getLatencySamples())
            setLatencySamples (engine.getLatency());

        outSmooth.setTargetValue (juce::Decibels::decibelsToGain (param ("output")));
        const auto g0 = outSmooth.getCurrentValue();
        outSmooth.skip (n);
        buffer.applyGainRamp (0, n, g0, outSmooth.getCurrentValue());
    }

    EditorSpec editorSpec() const override
    {
        return { "Tune", "Vocal pitch correction", {}, false, VisualEngine::spectrum };
    }

    juce::AudioProcessorEditor* createEditor() override;

    void getStateInformation (juce::MemoryBlock& dest) override
    {
        if (auto xml = state.copyState().createXml())
        {
            xml->createNewChildElement ("GRAPH")->setAttribute ("data", engine.graph.toBlock().toBase64Encoding());
            copyXmlToBinary (*xml, dest);
        }
    }

    void setStateInformation (const void* data, int size) override
    {
        if (auto xml = getXmlFromBinary (data, size))
        {
            if (auto* g = xml->getChildByName ("GRAPH"))
            {
                juce::MemoryBlock mb;
                if (mb.fromBase64Encoding (g->getStringAttribute ("data"))) engine.graph.fromBlock (mb);
                xml->removeChildElement (g, true);
            }
            if (xml->hasTagName (state.state.getType()))
                state.replaceState (juce::ValueTree::fromXml (*xml));
        }
    }

    /** UI helper: absolute scale mask the controller is using now. */
    uint16_t currentMask() const noexcept
    {
        uint16_t mask = 0;
        for (int i = 0; i < 12; ++i)
            if (noteParams[(size_t) i]->load() > 0.5f) mask |= (uint16_t) (1u << i);
        return tn::scaleMaskAbsolute (choice ("scale"), choice ("key"), mask);
    }

    void setParam (const juce::String& id, float plainValue)
    {
        if (auto* p = state.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (plainValue));
    }

    /** Switch to the custom scale (copying the current one) and set the note mask. */
    void setCustomMask (uint16_t mask)
    {
        setParam ("scale", (float) tn::customScale);
        for (int i = 0; i < 12; ++i) setParam ("n" + juce::String (i), (mask >> i) & 1 ? 1.0f : 0.0f);
    }

    tn::TuneEngine engine;
    std::atomic<bool> hostPlaying { false };
    std::atomic<double> hostSeconds { 0.0 };

private:
    void timerCallback() override
    {
        // MIDI scale learning (message thread): the notes played since LEARN was switched on
        const auto learning = flag ("learn");
        if (learning && ! wasLearning) learnedMask = 0;
        wasLearning = learning;
        const auto m = learnedMask.load();
        if (learning && m != 0 && m != appliedMask) { appliedMask = m; setCustomMask (m); }
        if (! learning) appliedMask = 0;
    }

    std::array<std::atomic<float>*, 12> noteParams {};
    std::atomic<uint16_t> learnedMask { 0 };
    uint16_t appliedMask = 0;
    bool wasLearning = false;
    juce::SmoothedValue<float> mixSmooth, outSmooth;
};

// =================================================================================================
/** The pitch CRT: LIVE (scrolling input / corrected pitch over the note grid) and GRAPH
    (captured timeline with draggable notes). Drawn with the shared phosphor model. */
class PitchScreen : public juce::Component, private juce::Timer
{
public:
    explicit PitchScreen (TunePlugin& p) : proc (p)
    {
        look.grid = false;
        look.curvature = 0.18f;
        look.scanlines = 0.3f;
        look.glow = 0.45f;
        hist.resize (histSize);
        startTimerHz (60);
    }

    bool graphView = false, follow = true;
    /** Offline rendering (snapshot tool): one display frame. */
    void tick() { timerCallback(); }
    std::function<void (const tn::DisplayFrame&)> onFrame;

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setColour (juce::Colours::black.withAlpha (0.55f));
        g.fillRoundedRectangle (r, 10.0f);
        auto inner = r.reduced (10.0f);
        g.setColour (colours::crtBlack);
        g.fillRoundedRectangle (inner, 8.0f);
        if (image.isValid())
            g.drawImage (image, inner, juce::RectanglePlacement::stretchToFit);
        drawOverlay (g, inner);
    }

    void resized() override
    {
        // phosphor buffer at the real pixel size (window scale x display scale, capped) so it stays sharp
        pixelScale = juce::jlimit (1.0f, 2.0f, (float) juce::Component::getApproximateScaleFactorForComponent (this));
        auto inner = getLocalBounds().reduced (10);
        screen.setSize (juce::jmax (64, juce::roundToInt ((float) inner.getWidth() * pixelScale)),
                        juce::jmax (64, juce::roundToInt ((float) inner.getHeight() * pixelScale)));
        image = juce::Image (juce::Image::ARGB, screen.getWidth(), screen.getHeight(), true);
    }

    // ---- interaction (GRAPH) ----
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (! graphView) return;
        dragBlob = blobAt (e.position);
        dragStartY = e.position.y;
        dragStartView = viewStart;
        if (dragBlob >= 0)
        {
            auto& b = blobs[(size_t) dragBlob];
            dragBaseCentre = b.centre + b.shift;
        }
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! graphView) return;
        if (dragBlob >= 0)
        {
            const auto semis = (dragStartY - e.position.y) / pxPerSemi();
            auto c = dragBaseCentre + semis;
            if (! e.mods.isAltDown()) c = std::round (c);
            applyBlob (dragBlob, c);
        }
        else
        {
            follow = false;
            viewStart = juce::jmax (0.0, dragStartView - (double) e.getDistanceFromDragStartX() / pxPerSec());
            if (e.getDistanceFromDragStartY() != 0)
                viewCentre += (float) (e.position.y - dragStartY) / pxPerSemi() * 0.15f;
        }
    }
    void mouseUp (const juce::MouseEvent&) override { dragBlob = -1; }
    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        if (! graphView) return;
        const auto b = blobAt (e.position);
        if (b >= 0) applyBlob (b, blobs[(size_t) b].centre);   // reset to the sung pitch
    }
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        if (! graphView) return;
        if (e.mods.isCommandDown() || e.mods.isCtrlDown())
            semisVisible = juce::jlimit (6.0f, 48.0f, semisVisible * (w.deltaY > 0 ? 0.85f : 1.18f));
        else if (e.mods.isShiftDown())
        {
            follow = false;
            viewStart = juce::jmax (0.0, viewStart - (double) w.deltaY * viewLength * 0.3);
        }
        else
        {
            const auto mouseT = viewStart + (double) (e.position.x - 10.0f) / pxPerSec();
            viewLength = juce::jlimit (1.0, 600.0, viewLength * (w.deltaY > 0 ? 0.8 : 1.25));
            viewStart = juce::jmax (0.0, mouseT - (double) (e.position.x - 10.0f) / pxPerSec());
        }
    }

    /** Snap every note to the scale (keeps the inner pitch movement, scaled by Straighten). */
    void correctAll()
    {
        rebuildBlobs (true);
        const auto mask = proc.currentMask();
        for (size_t i = 0; i < blobs.size(); ++i)
        {
            const auto c = blobs[i].centre;
            float best = std::round (c), bd = 1.0e9f;
            for (int k = (int) std::floor (c) - 6; k <= (int) std::floor (c) + 7; ++k)
                if (mask & (1u << (((k % 12) + 12) % 12)))
                    if (std::abs ((float) k - c) < bd) { bd = std::abs ((float) k - c); best = (float) k; }
            applyBlob ((int) i, best);
        }
    }
    void clearEdits() { proc.engine.graph.clearEdits(); rebuildBlobs (true); }
    void clearAll()   { proc.engine.graph.clearAll(); rebuildBlobs (true); }

private:
    struct Blob { int start, end; float centre, shift; };

    float pxPerSec() const noexcept  { return (float) ((double) (getWidth() - 20) / viewLength); }
    float pixelScale = 1.0f;
    float pxPerSemi() const noexcept { return (float) (getHeight() - 20) / semisVisible; }
    float yOf (float midi, float h) const noexcept { return h * 0.5f - (midi - viewCentre) * (h / semisVisible); }

    int blobAt (juce::Point<float> p) const
    {
        const auto t = viewStart + (double) (p.x - 10.0f) / pxPerSec();
        const auto f = tn::GraphTrack::frameOf (t);
        const auto h = (float) (getHeight() - 20);
        for (size_t i = 0; i < blobs.size(); ++i)
        {
            const auto& b = blobs[i];
            if (f < b.start - 2 || f > b.end + 2) continue;
            const auto y = yOf (b.centre + b.shift, h) + 10.0f;
            if (std::abs (p.y - y) < juce::jmax (10.0f, pxPerSemi() * 0.7f)) return (int) i;
        }
        return -1;
    }

    void applyBlob (int index, float newCentre)
    {
        auto& b = blobs[(size_t) index];
        auto& g = proc.engine.graph;
        const auto s = proc.param ("straighten") * 0.01f;
        for (int f = b.start; f <= b.end; ++f)
        {
            const auto d = g.detected (f);
            if (d <= tn::kNoPitch + 1.0f) continue;
            g.setEdit (f, (newCentre - b.centre) + s * (b.centre - d));
        }
        b.shift = newCentre - b.centre;
    }

    void rebuildBlobs (bool force)
    {
        auto& g = proc.engine.graph;
        const auto n = g.numFrames();
        if (! force && n == lastFrames) return;
        lastFrames = n;
        blobs.clear();
        std::vector<float> tmp;
        int start = -1, far = 0;
        float ref = 0.0f;
        auto close = [&] (int end)
        {
            if (start < 0 || end - start < 3) { start = -1; return; }
            tmp.clear();
            for (int f = start; f <= end; ++f) if (g.detected (f) > tn::kNoPitch + 1.0f) tmp.push_back (g.detected (f));
            std::nth_element (tmp.begin(), tmp.begin() + (long) tmp.size() / 2, tmp.end());
            const auto c = tmp[tmp.size() / 2];
            blobs.push_back ({ start, end, c, g.edit ((start + end) / 2) + 0.0f });
            auto& b = blobs.back();
            // shown shift = the edit at the most stable frame (minus the straighten part)
            b.shift = g.edit ((start + end) / 2) - 0.0f;
            start = -1;
        };
        for (int f = 0; f < n; ++f)
        {
            const auto d = g.detected (f);
            if (d <= tn::kNoPitch + 1.0f) { close (f - 1); continue; }
            if (start < 0) { start = f; ref = d; far = 0; continue; }
            if (std::abs (d - ref) > 0.75f) { if (++far >= 4) { close (f - 4); start = f - 3; ref = d; far = 0; } }
            else { far = 0; ref += (d - ref) * 0.05f; }
        }
        close (n - 1);
    }

    void timerCallback() override
    {
        // pull display frames
        auto& fifo = proc.engine.fifo;
        int s1, n1, s2, n2;
        fifo.prepareToRead (fifo.getNumReady(), s1, n1, s2, n2);
        auto take = [this] (const tn::DisplayFrame& f)
        {
            hist[(size_t) head] = f;
            head = (head + 1) % histSize;
            if (onFrame) onFrame (f);
        };
        for (int i = 0; i < n1; ++i) take (proc.engine.fifoData[(size_t) (s1 + i)]);
        for (int i = 0; i < n2; ++i) take (proc.engine.fifoData[(size_t) (s2 + i)]);
        fifo.finishedRead (n1 + n2);

        if (! isVisible() || screen.getWidth() <= 0) return;
        if (std::abs (juce::jlimit (1.0f, 2.0f, (float) juce::Component::getApproximateScaleFactorForComponent (this)) - pixelScale) > 0.01f)
            resized();   // the window was rescaled (transform): follow the new pixel size
        const auto dt = 1.0f / 60.0f;
        const auto w = (float) screen.getWidth(), h = (float) screen.getHeight();
        screen.decay (graphView ? 0.08f : 0.03f, dt);

        if (! graphView)
        {
            // follow the singer: centre on the recent median pitch
            float sum = 0.0f; int cnt = 0;
            for (int k = 0; k < 200; ++k)
            {
                const auto& f = hist[(size_t) ((head - 1 - k + histSize) % histSize)];
                if (f.voiced) { sum += f.outMidi; ++cnt; }
            }
            if (cnt > 10) viewCentreLive += (sum / (float) cnt - viewCentreLive) * 0.04f;
            const auto semis = 14.0f;
            auto y = [&] (float m) { return h * 0.5f - (m - viewCentreLive) * h / semis; };
            const auto step = w / (float) (histSize - 1);
            for (int k = 1; k < histSize; ++k)
            {
                const auto& a = hist[(size_t) ((head + k - 1) % histSize)];
                const auto& b = hist[(size_t) ((head + k) % histSize)];
                if (! a.voiced || ! b.voiced) continue;
                const auto x0 = (float) (k - 1) * step, x1 = (float) k * step;
                screen.line (x0, y (a.inMidi), x1, y (b.inMidi), 0.35f);
                screen.line (x0, y (a.outMidi), x1, y (b.outMidi), 1.1f);
                if (a.target > tn::kNoPitch + 1.0f && a.target == b.target)
                    screen.line (x0, y (a.target), x1, y (b.target), 0.12f);
            }
        }
        else
        {
            rebuildBlobs (false);
            auto& g = proc.engine.graph;
            const auto playT = proc.hostSeconds.load();
            if (follow && proc.hostPlaying.load())
                if (playT < viewStart || playT > viewStart + viewLength * 0.85)
                    viewStart = juce::jmax (0.0, playT - viewLength * 0.15);
            const auto f0 = tn::GraphTrack::frameOf (viewStart), f1 = tn::GraphTrack::frameOf (viewStart + viewLength) + 1;
            const auto pps = (float) (w / viewLength);
            auto x = [&] (int f) { return (float) (((double) f / tn::GraphTrack::framesPerSecond - viewStart) * pps); };
            // auto-centre the pitch range the first time data appears
            if (! centred && g.numFrames() > 0)
                for (int f = 0; f < g.numFrames(); ++f)
                    if (g.detected (f) > tn::kNoPitch + 1.0f) { viewCentre = g.detected (f); centred = true; break; }
            const auto stride = juce::jmax (1, (f1 - f0) / (int) w);
            for (int f = juce::jmax (1, f0); f < juce::jmin (f1, g.numFrames()); f += stride)
            {
                const auto pf = f - stride;
                const auto a = g.detected (pf), b = g.detected (f);
                if (a <= tn::kNoPitch + 1.0f || b <= tn::kNoPitch + 1.0f) continue;
                screen.line (x (pf), yOf (a, h), x (f), yOf (b, h), 0.3f);
                screen.line (x (pf), yOf (a + g.edit (pf), h), x (f), yOf (b + g.edit (f), h), 1.0f);
            }
            for (auto& b : blobs)
            {
                if (b.end < f0 || b.start > f1) continue;
                const auto yc = yOf (b.centre + b.shift, h), half = juce::jmax (3.0f, h / semisVisible * 0.42f);
                const auto xa = x (b.start), xb = x (b.end);
                screen.line (xa, yc - half, xb, yc - half, 0.25f);
                screen.line (xa, yc + half, xb, yc + half, 0.25f);
                screen.line (xa, yc - half, xa, yc + half, 0.25f);
                screen.line (xb, yc - half, xb, yc + half, 0.25f);
            }
            const auto px = (float) ((playT - viewStart) * pps);
            if (px >= 0.0f && px <= w) screen.line (px, 0.0f, px, h, 0.4f);
        }
        screen.resolve (image, look);
        repaint();
    }

    void drawOverlay (juce::Graphics& g, juce::Rectangle<float> area)
    {
        const auto h = area.getHeight();
        const auto centre = graphView ? viewCentre : viewCentreLive;
        const auto semis = graphView ? semisVisible : 14.0f;
        g.setFont (fonts::mono (11.0f));
        const auto lo = (int) std::floor (centre - semis * 0.5f), hi = (int) std::ceil (centre + semis * 0.5f);
        const auto mask = proc.currentMask();
        for (int m = lo; m <= hi; ++m)
        {
            const auto y = area.getY() + h * 0.5f - ((float) m - centre) * h / semis;
            if (y < area.getY() + 2 || y > area.getBottom() - 2) continue;
            const auto inScale = (mask >> (((m % 12) + 12) % 12)) & 1;
            g.setColour (colours::crtGrid.withAlpha (inScale ? 0.9f : 0.35f));
            g.drawHorizontalLine ((int) y, area.getX() + 44.0f, area.getRight() - 6.0f);
            if (semis <= 30.0f || m % 12 == 0)
            {
                g.setColour (colours::phosphor.withAlpha (inScale ? 0.55f : 0.22f));
                g.drawText (midiName ((float) m), juce::Rectangle<float> (area.getX() + 6, y - 7, 36, 14), juce::Justification::centredLeft);
            }
        }
        g.setColour (colours::phosphor.withAlpha (0.6f));
        g.setFont (fonts::mono (12.0f));
        const auto title = graphView ? juce::String ("GRAPH  ") + juce::String (viewStart, 1) + " s  +  " + juce::String (viewLength, 1) + " s"
                                         + (proc.flag ("capture") ? "   [CAPTURE]" : "")
                                     : juce::String ("LIVE PITCH   dim = input   bright = output");
        g.drawText (title, area.reduced (10, 6).removeFromTop (16), juce::Justification::centredRight);
        if (graphView && proc.engine.graph.numFrames() == 0)
        {
            g.setFont (fonts::mono (14.0f));
            g.drawText ("CAPTURE on + play the host to record the pitch. Drag notes, ALT = free, double-click = reset",
                        area, juce::Justification::centred);
        }
    }

    TunePlugin& proc;
    PhosphorScreen screen;
    CrtLook look;
    juce::Image image;
    static constexpr int histSize = 1600;   // 4 s at 400 frames/s
    std::vector<tn::DisplayFrame> hist;
    int head = 0;
    float viewCentreLive = 60.0f;
    // graph view
    double viewStart = 0.0, viewLength = 12.0, dragStartView = 0.0;
    float viewCentre = 60.0f, semisVisible = 18.0f, dragStartY = 0.0f, dragBaseCentre = 0.0f;
    bool centred = false;
    int dragBlob = -1, lastFrames = -1;
    std::vector<Blob> blobs;
};

// =================================================================================================
/** 12 note keys: lit = in the active scale. Clicking edits the custom scale. */
class KeyStrip : public juce::Component, private juce::Timer
{
public:
    explicit KeyStrip (TunePlugin& p) : proc (p) { startTimerHz (10); }
    void paint (juce::Graphics& g) override
    {
        const auto mask = proc.currentMask();
        const auto w = (float) getWidth() / 12.0f;
        for (int i = 0; i < 12; ++i)
        {
            auto r = juce::Rectangle<float> ((float) i * w, 0.0f, w, (float) getHeight()).reduced (3.0f, 2.0f);
            const auto black = noteNames()[i].contains ("#");
            g.setColour (juce::Colours::white.withAlpha (0.15f));
            g.fillRoundedRectangle (r.translated (0, 1), 3.0f);
            g.setColour (black ? colours::button : colours::knob);
            g.fillRoundedRectangle (r, 3.0f);
            const auto on = (mask >> i) & 1;
            auto led = juce::Rectangle<float> (r.getCentreX() - 5, r.getY() + 6, 10, 4);
            g.setColour (on ? colours::green : colours::crtGrid);
            g.fillRect (led);
            g.setColour (on ? colours::textLight : colours::textLight.withAlpha (0.4f));
            g.setFont (fonts::label (12.0f));
            g.drawText (noteNames()[i], r.withTrimmedTop (12), juce::Justification::centred);
        }
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        const auto i = juce::jlimit (0, 11, (int) (e.position.x / ((float) getWidth() / 12.0f)));
        proc.setCustomMask ((uint16_t) (proc.currentMask() ^ (1u << i)));
        repaint();
    }
private:
    void timerCallback() override { repaint(); }
    TunePlugin& proc;
};

// =================================================================================================
class TuneEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit TuneEditor (TunePlugin& p)
        : AudioProcessorEditor (p), proc (p), deck (p.visualState()), screen (p), keys (p)
    {
        setLookAndFeel (&lnf);
        VisualSources src { &p.inputTap, &p.outputTap, [this]
        {
            MeterSnapshot m;
            m.lufsM = proc.outputLoudness.getMomentary();
            m.lufsS = proc.outputLoudness.getShortTerm();
            m.lufsI = proc.outputLoudness.getIntegrated();
            m.lra = proc.outputLoudness.getRange();
            m.truePeakDb = proc.outputMeter.getCurrentDb();
            m.truePeakMaxDb = proc.outputMeter.getMaxDb();
            return m;
        } };
        src.latencySamples = [&p] { return p.getLatencySamples(); };
        deck.engine.setSources (src);
        deck.onFullScreenChanged = [this] (bool) { resized(); repaint(); };
        addChildComponent (deck);
        addAndMakeVisible (screen);
        addAndMakeVisible (keys);
        screen.onFrame = [this] (const tn::DisplayFrame& f) { if (f.voiced) lastFrame = f; voicedAge = f.voiced ? 0 : voicedAge + 1; };

        for (auto* b : { &liveTab, &graphTab, &visualTab })
        {
            addAndMakeVisible (b);
            b->setRadioGroupId (77);
        }
        liveTab.onClick = graphTab.onClick = visualTab.onClick = [this] { updateView(); };
        liveTab.setToggleState (true, juce::dontSendNotification);

        for (auto* b : { &correctAll, &clearEdits, &clearAll, &followBtn })
            addAndMakeVisible (b);
        followBtn.setToggleState (true, juce::dontSendNotification);
        correctAll.onClick = [this] { screen.correctAll(); };
        clearEdits.onClick = [this] { screen.clearEdits(); };
        clearAll.onClick = [this] { screen.clearAll(); };
        followBtn.onClick = [this] { screen.follow = followBtn.getToggleState(); };

        addGroup ("Tuning", { "mode", "inputType", "key", "scale", "midiMode", "learn", "a4" }, 0);
        addGroup ("Correction", { "retune", "humanize", "flex", "tracking", "hard" }, 0);
        addGroup ("Graph", { "capture", "straighten" }, 0);
        addGroup ("Vibrato", { "natVib", "vibShape", "vibRate", "vibDepth", "vibDelay", "vibOnset", "vibVar", "vibAmp" }, 1);
        addGroup ("Pitch / formant", { "transpose", "fine", "formant", "throat", "formantPreserve" }, 1);
        addGroup ("Output", { "mix", "output" }, 1);

        addAndMakeVisible (inBar);
        addAndMakeVisible (outBar);
        scaler.init (*this, 1320, 920, p.visualState());
        gpu.attachIfEnabled (*this);
        updateView();
        startTimerHz (30);
    }
    ~TuneEditor() override { gpu.detach(); setLookAndFeel (nullptr); }

    /** 0 = live, 1 = graph, 2 = visual (snapshot tool / tests). */
    void showView (int v)
    {
        (v == 0 ? liveTab : v == 1 ? graphTab : visualTab).setToggleState (true, juce::sendNotificationSync);
        updateView();
    }
    PitchScreen& getScreen() { return screen; }
    void tick() { timerCallback(); }

    void paint (juce::Graphics& g) override
    {
        if (deck.isFullScreen()) { g.fillAll (colours::crtBlack); return; }
        scaler.apply (g);   // drawn at design size, scaled with the window
        drawChassis (g, scaler.bounds(), "Tune", "Vocal pitch correction  /  Mastering Engine MX-2026");
        drawInsetPanel (g, meterColumn.toFloat());
        auto col = meterColumn.reduced (10);
        drawEngravedText (g, "Levels", col.removeFromTop (20).toFloat(), juce::Justification::centred, 12.0f, true);
        auto labels = col.removeFromTop (16);
        drawEngravedText (g, "In", labels.removeFromLeft (labels.getWidth() / 2).toFloat(), juce::Justification::centred, 10.0f, true);
        drawEngravedText (g, "Out", labels.toFloat(), juce::Justification::centred, 10.0f, true);

        auto readouts = readoutArea;
        auto box = [&] (const juce::String& caption, const juce::String& value, float size)
        {
            auto r = readouts.removeFromTop (62);
            drawEngravedText (g, caption, r.removeFromTop (18).toFloat(), juce::Justification::centredLeft, 10.0f, true);
            auto d = r.reduced (0, 3).toFloat();
            g.setColour (juce::Colours::black.withAlpha (0.5f));
            g.fillRoundedRectangle (d, 4.0f);
            g.setColour (colours::crtBlack);
            g.fillRoundedRectangle (d.reduced (2.0f), 3.0f);
            g.setColour (colours::phosphor);
            g.setFont (fonts::mono (size));
            g.drawText (value, d.reduced (10.0f, 0.0f), juce::Justification::centredRight);
        };
        const auto live = voicedAge < 40;
        const auto detC = live ? (lastFrame.inMidi - std::round (lastFrame.inMidi)) * 100.0f : 0.0f;
        box ("Input note", live ? midiName (lastFrame.inMidi) : juce::String ("--"), 26.0f);
        box ("Input cents", live ? (detC >= 0 ? "+" : "") + juce::String (detC, 1) + " ct" : juce::String ("--"), 20.0f);
        box ("Correction", live ? (lastFrame.correctionCents >= 0 ? "+" : "") + juce::String (juce::roundToInt (lastFrame.correctionCents)) + " ct" : juce::String ("--"), 20.0f);
        box ("Latency", juce::String (1000.0 * proc.getLatencySamples() / juce::jmax (1.0, proc.getSampleRate()), 1) + " ms", 16.0f);

        // correction meter: -100 .. +100 cents
        {
            auto r = readouts.removeFromTop (40).reduced (0, 6).toFloat();
            g.setColour (colours::crtBlack);
            g.fillRoundedRectangle (r, 3.0f);
            const auto cx = r.getCentreX();
            g.setColour (colours::crtGrid);
            g.drawVerticalLine ((int) cx, r.getY() + 2, r.getBottom() - 2);
            const auto v = live ? juce::jlimit (-100.0f, 100.0f, lastFrame.correctionCents) / 100.0f : 0.0f;
            const auto x = cx + v * (r.getWidth() * 0.5f - 4.0f);
            g.setColour (colours::green);
            g.fillRect (juce::Rectangle<float> (juce::jmin (cx, x), r.getY() + 4, std::abs (x - cx) + 1.0f, r.getHeight() - 8));
        }

        for (auto& p : panels)
        {
            drawInsetPanel (g, p.bounds.toFloat());
            drawEngravedText (g, p.name, p.bounds.toFloat().withHeight (22).translated (12, 3), juce::Justification::centredLeft, 11.0f, true);
            for (auto* c : p.items)
                if (dynamic_cast<Knob*> (c) == nullptr)
                    drawEngravedText (g, captions[c], c->getBounds().toFloat().withHeight (16).translated (0, -18),
                                      juce::Justification::centred, 10.0f, true);
        }
        drawInsetPanel (g, toolRow.toFloat());
    }

    void resized() override
    {
        const auto full = scaler.begin (*this);
        if (deck.isFullScreen())
        {
            for (auto* c : getChildren()) c->setVisible (c == &deck || EditorScaler::isResizer (c));
            deck.setBounds (full);
            scaler.end (*this);
            return;
        }
        for (auto* c : getChildren())
            if (c != &deck && c != &screen && c != &keys && ! isGraphTool (c)) c->setVisible (true);
        updateView();

        auto area = full.reduced (28, 8).withTrimmedTop (48).withTrimmedBottom (14);
        auto panelArea = area.removeFromBottom (160 * 2 + 8);
        area.removeFromBottom (8);
        meterColumn = area.removeFromRight (230);
        area.removeFromRight (8);

        auto tabs = area.removeFromTop (30);
        for (auto* b : { &liveTab, &graphTab, &visualTab }) { b->setBounds (tabs.removeFromLeft (110).reduced (2, 0)); }
        area.removeFromTop (6);
        toolRow = area.removeFromBottom (58);
        area.removeFromBottom (6);
        screen.setBounds (area);
        deck.setBounds (area);
        auto tr = toolRow.reduced (8, 7);
        keys.setBounds (tr.removeFromLeft (juce::jmin (480, tr.getWidth() / 2)));
        tr.removeFromLeft (12);
        for (auto* b : { &correctAll, &clearEdits, &clearAll, &followBtn })
            b->setBounds (tr.removeFromLeft (118).reduced (3, 6));

        auto col = meterColumn.reduced (10).withTrimmedTop (40);
        auto bars = col.removeFromTop (juce::jmax (60, col.getHeight() - 300));
        inBar.setBounds (bars.removeFromLeft (bars.getWidth() / 2).reduced (22, 0));
        outBar.setBounds (bars.reduced (22, 0));
        col.removeFromTop (6);
        readoutArea = col;

        for (int row = 0; row < 2; ++row)
        {
            auto rowArea = panelArea.removeFromTop (160);
            panelArea.removeFromTop (8);
            int units = 0, count = 0;
            for (auto& p : panels) if (p.row == row) { units += (int) p.items.size(); ++count; }
            const auto unit = (rowArea.getWidth() - 8 * (count - 1)) / juce::jmax (1, units);
            int seen = 0;
            for (auto& p : panels)
            {
                if (p.row != row) continue;
                ++seen;
                p.bounds = rowArea.removeFromLeft (seen == count ? rowArea.getWidth() : unit * (int) p.items.size());
                rowArea.removeFromLeft (8);
                auto inner = p.bounds.reduced (8, 8).withTrimmedTop (18);
                const auto iw = inner.getWidth() / juce::jmax (1, (int) p.items.size());
                for (auto* c : p.items)
                {
                    auto cell = inner.removeFromLeft (iw);
                    if (dynamic_cast<Knob*> (c) != nullptr) c->setBounds (cell.reduced (2, 0));
                    else c->setBounds (cell.withSizeKeepingCentre (juce::jmin (cell.getWidth() - 6, 150), 30).translated (0, 8));
                }
            }
        }
        scaler.end (*this);
    }

private:
    struct Panel { juce::String name; int row; juce::Rectangle<int> bounds; std::vector<juce::Component*> items; };

    bool isGraphTool (juce::Component* c) const
    {
        return c == &correctAll || c == &clearEdits || c == &clearAll || c == &followBtn;
    }

    void addGroup (const juce::String& name, const juce::StringArray& ids, int row)
    {
        Panel panel { name, row, {}, {} };
        for (auto& id : ids)
        {
            auto* param = proc.state.getParameter (id);
            juce::Component* c = nullptr;
            if (dynamic_cast<juce::AudioParameterChoice*> (param) != nullptr)
            {
                auto* box = combos.add (new juce::ComboBox());
                box->addItemList (param->getAllValueStrings(), 1);
                comboAttachments.add (new juce::AudioProcessorValueTreeState::ComboBoxAttachment (proc.state, id, *box));
                c = box;
            }
            else if (dynamic_cast<juce::AudioParameterBool*> (param) != nullptr)
            {
                auto* b = buttons.add (new HardButton (param->getName (24), true));
                buttonAttachments.add (new juce::AudioProcessorValueTreeState::ButtonAttachment (proc.state, id, *b));
                c = b;
            }
            else
                c = knobs.add (new Knob (proc.state, id, param->getName (16)));
            captions[c] = param->getName (16);
            addAndMakeVisible (c);
            panel.items.push_back (c);
        }
        panels.push_back (panel);
    }

    void updateView()
    {
        const auto visual = visualTab.getToggleState();
        const auto graph = graphTab.getToggleState();
        deck.setVisible (visual);
        screen.setVisible (! visual);
        screen.graphView = graph;
        keys.setVisible (true);
        for (auto* b : { &correctAll, &clearEdits, &clearAll, &followBtn }) b->setVisible (graph);
        // switching to GRAPH also switches the processor to graph mode (and back)
        const auto wantMode = graph ? 1.0f : 0.0f;
        if (! visual && (float) proc.choice ("mode") != wantMode && userClicked) proc.setParam ("mode", wantMode);
        userClicked = true;
    }

    void timerCallback() override
    {
        inBar.setValue (proc.getInputPeakDb());
        outBar.setValue (proc.outputMeter.getCurrentDb());
        // keep the tab in step with the Mode parameter (automation, preset load)
        const auto graphMode = proc.choice ("mode") == 1;
        if (! visualTab.getToggleState() && graphMode != graphTab.getToggleState())
        {
            userClicked = false;
            (graphMode ? graphTab : liveTab).setToggleState (true, juce::sendNotificationSync);
        }
        if (! deck.isFullScreen()) repaint (scaler.toWindow (meterColumn));
    }

    TunePlugin& proc;
    XalzaLookAndFeel lnf;
    VisualDeck deck;
    PitchScreen screen;
    KeyStrip keys;
    HardButton liveTab { "Live", true }, graphTab { "Graph", true }, visualTab { "Visual", true };
    HardButton correctAll { "Correct all" }, clearEdits { "Clear edits" }, clearAll { "Clear all" }, followBtn { "Follow", true };
    juce::OwnedArray<Knob> knobs;
    juce::OwnedArray<juce::ComboBox> combos;
    juce::OwnedArray<HardButton> buttons;
    juce::OwnedArray<juce::AudioProcessorValueTreeState::ComboBoxAttachment> comboAttachments;
    juce::OwnedArray<juce::AudioProcessorValueTreeState::ButtonAttachment> buttonAttachments;
    std::map<juce::Component*, juce::String> captions;
    std::vector<Panel> panels;
    LevelBar inBar { -60.0f, 0.0f }, outBar { -60.0f, 0.0f };
    juce::Rectangle<int> meterColumn, readoutArea, toolRow;
    tn::DisplayFrame lastFrame;
    int voicedAge = 1000;
    bool userClicked = false;
    EditorScaler scaler;
    xalza::GpuRenderer gpu;   // last: detached first
};

juce::AudioProcessorEditor* TunePlugin::createEditor()
{
    auto vs = visualState();
    if (! vs.hasProperty ("mode")) vs.setProperty ("mode", VisualEngine::spectrum, nullptr);
    return new TuneEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new TunePlugin(); }
