// XAZA NOTE EDITOR - note model: segmentation of the captured pitch track into notes and per-note edits
// turned into the per-frame shift the engine applies (GraphTrack edits). Message thread only.
#pragma once
#include "NoteEditorEngine.h"
#include <algorithm>
#include <cmath>
#include <vector>

namespace xaza::ned
{
struct Note
{
    int start = 0, end = 0;        // frames [start, end)
    float center = 0.0f;           // pitch centre (MIDI), mean of the middle 60 % of the note
    float shift = 0.0f;            // user's move in semitones
    float drift = -1.0f;           // per-note drift correction 0..1 (< 0: use the global value)
    bool selected = false;
    float newCenter() const noexcept { return center + shift; }
};

struct Segmentation
{
    int minFrames = 6;             // 60 ms
    float splitSemis = 0.5f;       // a sustained move this large starts a new note
    int splitFrames = 5;           // ... for this many frames (50 ms)
};

/** Median of 5 around frame i of a voiced run (ignores unvoiced neighbours). */
inline float median5 (const GraphTrack& g, int i, int lo, int hi) noexcept
{
    float v[5]; int n = 0;
    for (int k = std::max (lo, i - 2); k <= std::min (hi - 1, i + 2); ++k) v[n++] = g.detected (k);
    std::sort (v, v + n);
    return v[n / 2];
}

inline float noteCenter (const GraphTrack& g, int start, int end) noexcept
{
    const int len = end - start, a = start + len / 5, b = std::max (a + 1, end - len / 5);
    double s = 0; int n = 0;
    for (int f = a; f < b; ++f) { const float m = g.detected (f); if (m > 0.0f) { s += m; ++n; } }
    return n > 0 ? (float) (s / n) : g.detected (start);
}

/** Splits the captured track into notes. */
inline std::vector<Note> segmentNotes (const GraphTrack& g, const Segmentation& p = {})
{
    std::vector<Note> notes;
    const int total = g.numFrames();
    int f = 0;
    while (f < total)
    {
        while (f < total && g.detected (f) <= 0.0f) ++f;
        const int runStart = f;
        while (f < total && g.detected (f) > 0.0f) ++f;
        const int runEnd = f;
        if (runEnd - runStart < p.minFrames) continue;
        int noteStart = runStart, away = 0;
        double sum = 0; int cnt = 0;
        for (int i = runStart; i < runEnd; ++i)
        {
            const float m = median5 (g, i, runStart, runEnd);
            const float mean = cnt > 0 ? (float) (sum / cnt) : m;
            if (std::abs (m - mean) > p.splitSemis && cnt >= p.minFrames) ++away; else away = 0;
            if (away >= p.splitFrames)
            {
                const int cut = i - away + 1;
                notes.push_back ({ noteStart, cut, noteCenter (g, noteStart, cut) });
                noteStart = cut; away = 0; sum = 0; cnt = 0;
                for (int k = cut; k <= i; ++k) { sum += median5 (g, k, runStart, runEnd); ++cnt; }
                continue;
            }
            sum += m; ++cnt;
        }
        if (runEnd - noteStart >= p.minFrames || notes.empty() || notes.back().end != noteStart)
            notes.push_back ({ noteStart, runEnd, noteCenter (g, noteStart, runEnd) });
        else
            notes.back().end = runEnd, notes.back().center = noteCenter (g, notes.back().start, runEnd);   // too short: joins the previous note
    }
    return notes;
}

/** Keeps the user's edits across a new segmentation: each new note takes the edits of the old note it overlaps most. */
inline void carryEdits (const std::vector<Note>& old, std::vector<Note>& fresh)
{
    for (auto& n : fresh)
    {
        int best = 0; const Note* src = nullptr;
        for (const auto& o : old)
        {
            const int ov = std::min (n.end, o.end) - std::max (n.start, o.start);
            if (ov > best) { best = ov; src = &o; }
        }
        if (src != nullptr && best * 2 >= n.end - n.start)
        {
            n.shift = src->shift + (src->center - n.center);   // same absolute target pitch
            if (std::abs (src->shift) < 1.0e-6f) n.shift = 0.0f;
            n.drift = src->drift; n.selected = src->selected;
        }
    }
}

/** Global macros. centre: move every note's centre toward the nearest semitone (0..1); drift: remove the slow wander of the pitch around the centre (0..1), vibrato stays. */
struct Macros { float centre = 0.0f, drift = 0.0f; };
inline constexpr int driftHalf = 12;   // frames each side (250 ms window at 100 frames/s)

/** Final centre of a note (MIDI) after its own move and the global centre correction. */
inline float finalCenter (const Note& n, const Macros& m) noexcept
{
    const float moved = n.newCenter();
    if (std::abs (n.shift) > 1.0e-6f) return moved;              // a moved note sits where the user put it
    return moved + m.centre * (std::round (moved) - moved);
}

/** Writes the per-frame shift (semitones) into the track's edits; frames outside notes get 0. */
inline void applyEdits (GraphTrack& g, const std::vector<Note>& notes, const Macros& m)
{
    const int total = g.numFrames();
    std::vector<float> shift ((size_t) total, 0.0f);
    for (const auto& n : notes)
    {
        const float base = finalCenter (n, m) - n.center;
        const float drift = n.drift >= 0.0f ? n.drift : m.drift;
        for (int f = n.start; f < n.end && f < total; ++f)
        {
            // slow deviation from the centre: 250 ms moving average inside the note (keeps vibrato, removes wander)
            double s = 0; int c = 0;
            for (int k = std::max (n.start, f - driftHalf); k <= std::min (n.end - 1, f + driftHalf); ++k)
                if (const float p = g.detected (k); p > 0.0f) { s += p - n.center; ++c; }
            shift[(size_t) f] = base - (c > 0 ? drift * (float) (s / c) : 0.0f);
        }
    }
    for (int f = 0; f < total; ++f) g.setEdit (f, shift[(size_t) f]);
}
} // namespace xaza::ned
