// XAZA NOTE EDITOR (catalogue 062): the captured take and its playback. Detector and shifter are the ones of XazaDSP Core
// (VoiceTuning.h, shared with 061). No allocation after prepare(); process() runs on the audio thread.
#pragma once
#include <xazadsp/VoiceTuning.h>

namespace xaza::ned
{
using namespace xaza::voice;

/** The take along the host timeline: sung pitch per 10 ms frame and the edit applied to it. Written by the audio thread
    (pitch) and by the message thread (edits); values are atomic, there are no locks. */
class GraphTrack
{
public:
    static constexpr int framesPerSecond = 100;
    static constexpr int capacity = framesPerSecond * 60 * 20;   // 20 minutes

    GraphTrack() : det (new std::atomic<float>[capacity]), shift (new std::atomic<float>[capacity]), move (new std::atomic<float>[capacity]) { clearAll(); }

    void clearAll() noexcept
    {
        for (int i = 0; i < capacity; ++i) { det[i].store (kNoPitch); shift[i].store (0.0f); move[i].store (0.0f); }
        used.store (0);
    }

    static int frameOf (double seconds) noexcept { return (int) std::floor (seconds * framesPerSecond); }
    static double centreOf (int f) noexcept { return (f + 0.5) / framesPerSecond; }
    bool valid (int f) const noexcept { return f >= 0 && f < capacity; }

    void capture (int f, float midi) noexcept
    {
        if (! valid (f)) return;
        det[f].store (midi, std::memory_order_relaxed);
        if (f + 1 > used.load (std::memory_order_relaxed)) used.store (f + 1, std::memory_order_relaxed);
    }
    float detected (int f) const noexcept { return valid (f) ? det[f].load (std::memory_order_relaxed) : kNoPitch; }
    /** Total shift of the frame in semitones. */
    float edit (int f) const noexcept     { return valid (f) ? shift[f].load (std::memory_order_relaxed) : 0.0f; }
    /** The part of it that moves the note to another pitch with the timbre kept. */
    float moved (int f) const noexcept    { return valid (f) ? move[f].load (std::memory_order_relaxed) : 0.0f; }
    void setEdit (int f, float semis, float movedSemis = 0.0f) noexcept
    {
        if (! valid (f)) return;
        shift[f].store (semis, std::memory_order_relaxed);
        move[f].store (movedSemis, std::memory_order_relaxed);
    }
    int numFrames() const noexcept { return used.load (std::memory_order_relaxed); }

    /** Saved as frame count, then pitch and shift of every frame (same layout since 1.0). */
    std::vector<uint8_t> toBlock() const
    {
        const auto n = numFrames();
        std::vector<uint8_t> mb ((size_t) n * 8 + 4, 0);
        std::memcpy (mb.data(), &n, 4);
        for (int i = 0; i < n; ++i)
        {
            const float v[2] { det[i].load(), shift[i].load() };
            std::memcpy (mb.data() + 4 + i * 8, v, 8);
        }
        return mb;
    }
    void fromBlock (const void* data, size_t bytes) noexcept
    {
        clearAll();
        if (bytes < 4) return;
        int n = 0;
        std::memcpy (&n, data, 4);
        n = detail::jlimit (0, detail::jmin (capacity, (int) ((bytes - 4) / 8)), n);
        for (int i = 0; i < n; ++i)
        {
            float v[2];
            std::memcpy (v, static_cast<const char*> (data) + 4 + i * 8, 8);
            det[i].store (std::isfinite (v[0]) ? v[0] : kNoPitch);
            shift[i].store (std::isfinite (v[1]) ? detail::jlimit (-36.0f, 36.0f, v[1]) : 0.0f);
        }
        used.store (n);
    }

private:
    std::unique_ptr<std::atomic<float>[]> det, shift, move;
    std::atomic<int> used { 0 };
};

/** Writes the sung pitch into the track while capturing; otherwise plays the voice with the edits of the track.
    Where nothing is edited the output is the delayed input. */
class TakeEngine : private EditSource
{
public:
    TakeEngine() { tune.edits = this; }

    void prepare (double sampleRate, int channels) { sr = sampleRate; tune.prepare (sr, channels); forget(); }
    void reset() { tune.reset(); forget(); }
    int getLatency() const noexcept { return tune.getLatency(); }

    TuneEngine tune;
    GraphTrack graph;
    bool capture = false;
    /** Frames written since startCapture(). */
    std::atomic<int> firstCaptured { GraphTrack::capacity }, lastCaptured { -1 };
    void startCapture() noexcept { firstCaptured = GraphTrack::capacity; lastCaptured = -1; }

    /** Host timeline of the first sample in the next process() call. */
    void setHostPosition (bool nowPlaying, double seconds) noexcept
    {
        const auto at = tune.samplesProcessed();
        const auto o = seconds - (double) at / sr;
        if (nowPlaying && (! playing || std::abs (o - offset) > 0.005))      // start, loop or jump
        {
            previousOffset = offset; wasPlaying = playing;
            jumpAt = (double) at; lastTime = -1.0;
        }
        else if (! nowPlaying && playing) lastTime = -1.0;
        playing = nowPlaying;
        if (playing) offset = o;
    }

    void process (float* const* io, int channels, int numSamples, float mixStart, float mixEnd) noexcept
    {
        tune.process (io, channels, numSamples, mixStart, mixEnd);
    }

private:
    void forget() noexcept { playing = wasPlaying = false; jumpAt = 0.0; lastTime = -1.0; }

    void edit (double sample, bool voiced, float midi, float& follow, float& extra) noexcept override
    {
        const bool before = sample < jumpAt;                                 // still from the place before the jump
        if (before ? ! wasPlaying : ! playing) return;
        const auto t = (before ? previousOffset : offset) + sample / sr;
        if (capture)
        {
            if (! before) write (t, voiced ? midi : kNoPitch);
            return;
        }
        if (! voiced) return;
        const auto pos = t * GraphTrack::framesPerSecond - 0.5;
        const auto f = (int) std::floor (pos);
        const auto a = (float) (pos - f);
        extra = graph.moved (f) + a * (graph.moved (f + 1) - graph.moved (f));
        follow = graph.edit (f) + a * (graph.edit (f + 1) - graph.edit (f)) - extra;
    }

    /** Estimates come every 2.5 ms: fills each frame whose centre has just been passed. */
    void write (double t, float midi) noexcept
    {
        if (lastTime >= 0.0 && t <= lastTime) return;
        const bool joined = lastTime >= 0.0 && t - lastTime < 0.05;
        const auto from = joined ? lastTime : t - 0.0025;
        for (int f = GraphTrack::frameOf (from) - 1; GraphTrack::centreOf (f) <= t; ++f)
        {
            const auto c = GraphTrack::centreOf (f);
            if (c <= from || f < 0) continue;
            const auto a = (float) ((c - from) / (t - from));
            const bool both = joined && midi > 0.0f && lastMidi > 0.0f && std::abs (midi - lastMidi) < 1.0f;
            graph.capture (f, both ? lastMidi + a * (midi - lastMidi) : (a < 0.5f && joined ? lastMidi : midi));
            if (f < firstCaptured.load()) firstCaptured = f;
            if (f > lastCaptured.load()) lastCaptured = f;
        }
        lastTime = t; lastMidi = midi;
    }

    double sr = 48000.0, offset = 0.0, previousOffset = 0.0, jumpAt = 0.0, lastTime = -1.0;
    float lastMidi = kNoPitch;
    bool playing = false, wasPlaying = false;
};
} // namespace xaza::ned
