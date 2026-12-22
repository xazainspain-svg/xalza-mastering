// XAZA NOTE EDITOR - note model: segmentation of the captured pitch track into notes and per-note edits
// turned into the per-frame shift the engine applies. Message thread only.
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
    bool ok = false;               // the user has listened to it and left it as it is
    float newCenter() const noexcept { return center + shift; }
    bool isMoved() const noexcept { return std::abs (shift) > 1.0e-4f; }
};

struct Segmentation
{
    int minFrames = 6;             // 60 ms
    float changeCost = 8.0f;       // a new note must explain at least this much: semitones x frames (1 st during 80 ms)
    float outlier = 1.5f;          // a frame never costs more than this (consonants, cracks)
    float sameNote = 0.45f;        // neighbours closer than this are one drifting note
    int bridge = 3;                // the pitch may be lost for this many frames inside a note
};

inline float noteCenter (const GraphTrack& g, int start, int end) noexcept
{
    const int len = end - start, a = start + len / 5, b = std::max (a + 1, end - len / 5);
    double s = 0; int n = 0;
    for (int f = a; f < b; ++f) { const float m = g.detected (f); if (m > 0.0f) { s += m; ++n; } }
    return n > 0 ? (float) (s / n) : g.detected (start);
}

/** Best sequence of constant pitches for the voiced run [lo, hi): least absolute deviation plus a fixed cost per change.
    Vibrato swings around its note cost less than two changes, so it stays in one piece. Returns the first frame of each piece. */
inline std::vector<int> splitRun (const GraphTrack& g, int lo, int hi, const Segmentation& p)
{
    constexpr float step = 0.25f;
    float mn = 1.0e9f, mx = -1.0e9f;
    for (int f = lo; f < hi; ++f) { const float m = g.detected (f); mn = std::min (mn, m); mx = std::max (mx, m); }
    const int states = (int) std::ceil ((mx - mn) / step) + 1, n = hi - lo;
    std::vector<float> cost ((size_t) states, 0.0f);
    std::vector<int> from ((size_t) n, 0);                                    // best state before each frame
    std::vector<uint8_t> changed ((size_t) n * (size_t) states, 0);
    for (int i = 0; i < n; ++i)
    {
        const auto best = (int) (std::min_element (cost.begin(), cost.end()) - cost.begin());
        const float jump = cost[(size_t) best] + p.changeCost, m = g.detected (lo + i);
        from[(size_t) i] = best;
        for (int s = 0; s < states; ++s)
        {
            auto& c = cost[(size_t) s];
            if (i > 0 && jump < c) { c = jump; changed[(size_t) i * (size_t) states + (size_t) s] = 1; }
            c += std::min (p.outlier, std::abs (m - (mn + step * (float) s)));
        }
    }
    std::vector<int> starts;
    int s = (int) (std::min_element (cost.begin(), cost.end()) - cost.begin());
    for (int i = n - 1; i > 0; --i)
        if (changed[(size_t) i * (size_t) states + (size_t) s]) { starts.push_back (lo + i); s = from[(size_t) i]; }
    starts.push_back (lo);
    std::reverse (starts.begin(), starts.end());
    return starts;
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
        const int lo = f;
        while (f < total && g.detected (f) > 0.0f) ++f;
        if (f - lo < p.minFrames) continue;
        const auto starts = splitRun (g, lo, f, p);
        std::vector<Note> run;
        for (size_t i = 0; i < starts.size(); ++i)
        {
            const int a = starts[i], b = i + 1 < starts.size() ? starts[i + 1] : f;
            run.push_back ({ a, b, noteCenter (g, a, b) });
        }
        // too short, or the same note drifting: join the neighbour with the closest pitch
        for (size_t i = 0; run.size() > 1 && i < run.size();)
        {
            const float left = i > 0 ? std::abs (run[i].center - run[i - 1].center) : 1.0e9f;
            const float right = i + 1 < run.size() ? std::abs (run[i].center - run[i + 1].center) : 1.0e9f;
            if (run[i].end - run[i].start >= p.minFrames && std::min (left, right) >= p.sameNote) { ++i; continue; }
            const size_t k = left <= right ? i - 1 : i;
            run[k].end = run[k + 1].end;
            run[k].center = noteCenter (g, run[k].start, run[k].end);
            run.erase (run.begin() + (long) k + 1);
            i = 0;
        }
        size_t first = 0;
        if (! notes.empty() && run[0].start - notes.back().end <= p.bridge && std::abs (run[0].center - notes.back().center) < p.sameNote)
        {
            notes.back().end = run[0].end;
            notes.back().center = noteCenter (g, notes.back().start, notes.back().end);
            first = 1;
        }
        notes.insert (notes.end(), run.begin() + (long) first, run.end());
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
            n.shift = src->isMoved() ? src->shift + (src->center - n.center) : 0.0f;   // same absolute target pitch
            n.drift = src->drift; n.selected = src->selected; n.ok = src->ok;
        }
    }
}

/** After recording over [first, last]: the notes sung again replace the old ones there, the rest keeps its edits and cuts. */
inline std::vector<Note> replaceRange (const std::vector<Note>& old, const std::vector<Note>& fresh, int first, int last)
{
    std::vector<Note> out;
    for (const auto& o : old) if (o.end <= first || o.start > last) out.push_back (o);
    const auto kept = out;
    for (const auto& n : fresh)
        if (std::none_of (kept.begin(), kept.end(), [&] (const Note& k) { return k.start < n.end && n.start < k.end; })) out.push_back (n);
    std::sort (out.begin(), out.end(), [] (const Note& a, const Note& b) { return a.start < b.start; });
    return out;
}

/** Cuts note `index` at `frame`; both halves keep its edits. */
inline bool splitNote (const GraphTrack& g, std::vector<Note>& notes, int index, int frame)
{
    if (index < 0 || index >= (int) notes.size()) return false;
    auto& a = notes[(size_t) index];
    if (frame - a.start < 3 || a.end - frame < 3) return false;
    Note b = a;
    const float target = a.newCenter();
    a.end = b.start = frame;
    for (auto* n : { &a, &b })
    {
        n->center = noteCenter (g, n->start, n->end);
        n->ok = false;
        if (n->isMoved()) n->shift = target - n->center;
    }
    notes.insert (notes.begin() + index + 1, b);
    return true;
}

/** Joins the selected notes that touch each other (no more than 100 ms of silence between them). */
inline bool joinSelected (const GraphTrack& g, std::vector<Note>& notes)
{
    bool any = false;
    for (size_t i = 0; i + 1 < notes.size();)
    {
        auto& a = notes[i]; const auto& b = notes[i + 1];
        if (! a.selected || ! b.selected || b.start - a.end > 10) { ++i; continue; }
        const bool moved = a.isMoved(); const float target = a.newCenter();
        a.end = b.end;
        a.center = noteCenter (g, a.start, a.end);
        a.shift = moved ? target - a.center : 0.0f;
        a.ok = false;
        notes.erase (notes.begin() + (long) i + 1);
        any = true;
    }
    return any;
}

/** Key of the take: seconds sung on each pitch class against the key profiles. */
inline KeyDetector::Result estimateKey (const std::vector<Note>& notes)
{
    std::array<float, 12> hist {};
    float seconds = 0.0f;
    for (const auto& n : notes)
    {
        const float len = (float) (n.end - n.start) / GraphTrack::framesPerSecond, lower = std::floor (n.center), a = n.center - lower;
        const int pc = ((int) lower % 12 + 12) % 12;
        hist[(size_t) pc] += len * (1.0f - a);
        hist[(size_t) ((pc + 1) % 12)] += len * a;
        seconds += len;
    }
    return seconds < 2.0f ? KeyDetector::Result {} : KeyDetector::estimate (hist);
}

/** Global macros. centre: move every note's centre toward the nearest note of the scale (0..1); drift: remove the slow wander of the
    pitch around the centre (0..1); vibrato: scale the fast movement (1 = as sung). */
struct Macros { float centre = 0.0f, drift = 0.0f, vibrato = 1.0f; uint16_t scale = 0x0fff; };
inline constexpr int driftHalf = 12;      // frames each side (250 ms window at 100 frames/s)
inline constexpr int glideHalf = 3;       // frames each side of a cut between two touching notes
inline constexpr float moveFrom = 1.0f;   // larger moves keep the timbre by transposing instead of reading faster

/** Note of the scale nearest to `midi`. */
inline float nearestInScale (float midi, uint16_t mask) noexcept
{
    float best = std::round (midi), bd = 1.0e9f;
    for (int n = (int) std::floor (midi) - 11; n <= (int) std::floor (midi) + 12; ++n)
        if ((mask >> (((n % 12) + 12) % 12)) & 1)
            if (const float d = std::abs ((float) n - midi); d < bd) { bd = d; best = (float) n; }
    return best;
}

/** Final centre of a note (MIDI) after its own move and the global centre correction. */
inline float finalCenter (const Note& n, const Macros& m) noexcept
{
    if (n.isMoved()) return n.newCenter();                       // a moved note sits where the user put it
    return n.center + m.centre * (nearestInScale (n.center, m.scale) - n.center);
}

/** Worth a listen: still out of tune, or sung so far between two notes of the scale (or so far from any) that the automatic
    choice may be the wrong one. Notes under 0.1 s are left out: nobody hears their pitch. */
inline bool needsCheck (const Note& n, const Macros& m) noexcept
{
    if (n.ok || n.isMoved() || n.end - n.start < (int) (0.1 * GraphTrack::framesPerSecond)) return false;
    const float to = finalCenter (n, m), nearest = nearestInScale (n.center, m.scale), off = n.center - nearest;
    if (std::abs (to - nearestInScale (to, m.scale)) > 0.25f || std::abs (off) > 0.5f) return true;
    // the next note of the scale on the side the voice leaned to
    float other = nearest;
    do other += off < 0.0f ? -1.0f : 1.0f; while (((m.scale >> ((((int) std::lround (other) % 12) + 12) % 12)) & 1) == 0 && std::abs (other - nearest) < 12.0f);
    return std::abs (other - n.center) - std::abs (off) < 0.3f;
}

/** Writes the per-frame shift (semitones) into the track's edits. */
inline void applyEdits (GraphTrack& g, const std::vector<Note>& notes, const Macros& m)
{
    const int total = g.numFrames();
    std::vector<float> shift ((size_t) total, 0.0f), move ((size_t) total, 0.0f);
    auto baseOf = [&] (const Note& n) { return finalCenter (n, m) - n.center; };
    auto moveOf = [&] (const Note& n) { const float b = baseOf (n); return std::abs (b) > moveFrom ? b : 0.0f; };
    for (size_t i = 0; i < notes.size(); ++i)
    {
        const auto& n = notes[i];
        const auto* before = i > 0 && n.start - notes[i - 1].end <= 1 ? &notes[i - 1] : nullptr;
        const auto* after = i + 1 < notes.size() && notes[i + 1].start - n.end <= 1 ? &notes[i + 1] : nullptr;
        const float drift = n.drift >= 0.0f ? n.drift : m.drift;
        for (int f = n.start; f < n.end && f < total; ++f)
        {
            float base = baseOf (n), mv = moveOf (n);
            // touching notes: glide from one shift to the other around the cut
            auto blend = [&] (const Note& other, float distance)    // distance from the cut, 0..glideHalf
            {
                const float u = 0.5f - 0.5f * distance / (float) glideHalf, w = u * u * (3.0f - 2.0f * u);
                base += w * (baseOf (other) - base); mv += w * (moveOf (other) - mv);
            };
            if (before != nullptr && f - n.start < glideHalf) blend (*before, (float) (f - n.start) + 0.5f);
            else if (after != nullptr && n.end - f <= glideHalf) blend (*after, (float) (n.end - f) - 0.5f);
            // slow deviation from the centre: 250 ms moving average inside the note; the rest is vibrato
            double s = 0; int c = 0;
            for (int k = std::max (n.start, f - driftHalf); k <= std::min (n.end - 1, f + driftHalf); ++k)
                if (const float p = g.detected (k); p > 0.0f) { s += p - n.center; ++c; }
            const float slow = c > 0 ? (float) (s / c) : 0.0f, p = g.detected (f);
            const float fast = p > 0.0f ? p - n.center - slow : 0.0f;
            shift[(size_t) f] = base - drift * slow + (m.vibrato - 1.0f) * fast;
            move[(size_t) f] = mv;
        }
        // hold the edit a little outside the note, so that its very first and last periods are never left unshifted
        const int s0 = n.start, e0 = std::min (n.end, total) - 1;
        if (e0 < s0) continue;
        for (int k = 1; k <= 4; ++k)
        {
            if (before == nullptr && s0 - k >= 0 && (i == 0 || s0 - k >= notes[i - 1].end)) { shift[(size_t) (s0 - k)] = shift[(size_t) s0]; move[(size_t) (s0 - k)] = move[(size_t) s0]; }
            if (after == nullptr && e0 + k < total && (i + 1 == notes.size() || e0 + k < notes[i + 1].start)) { shift[(size_t) (e0 + k)] = shift[(size_t) e0]; move[(size_t) (e0 + k)] = move[(size_t) e0]; }
        }
    }
    for (int f = 0; f < total; ++f) g.setEdit (f, shift[(size_t) f], move[(size_t) f]);
}
} // namespace xaza::ned
