// The job of this plug-in: BREATHE IN TIME. Listens, rehearses with its own engine, sets the controls. See 00_CORE/ui/XazaAssist.h.
#pragma once
#include "XazaAssist.h"

namespace xazaui
{
struct Assistant
{
    static constexpr Job job { "BREATHE IN TIME", "Finds the tempo and makes the compressor recover just before the next beat.", "Play the drums or the beat bus.", 10.0 };

    template <class Rehearsal> static juce::String solve (Rehearsal& r)
    {
        using namespace xaza::ear; using juce::String;
        const auto dry = r.excerpt(); const double bpm = tempo (r.in), beat = bpm > 0.0 ? 60000.0 / bpm : 0.0; const double times[] = { 100, 300, 600, 1200 }; int rel = 4;
        for (int i = 0; i < 4 && beat > 0.0; ++i) if (times[i] <= 0.95 * beat) rel = i;
        r.set ("release", rel); r.set ("attack", punch (r.in) > 8.0 ? 5 : 4); r.set ("ratio", 1); r.set ("schpf", 2); r.set ("makeup", 0); r.set ("mix", 100);
        const double top = percentile (frames (dry, 10.0), 0.97);
        const double is = r.search ("threshold", top - 24.0, std::min (0.0, top + 3.0), 3.0, [&] (const Sound& s) { return grip (dry, s).deep; }); r.match ("makeup");
        return (bpm > 0.0 ? String (bpm, 1) + " BPM: a beat lasts " + msText (beat) + ", so release " + r.text ("release") + " recovers in time" : String ("No steady beat, so the release is on Auto")) + ". The needle dips " + dbText (is) + " on the hits; makeup " + r.text ("makeup") + ".";
    }
};
} // namespace xazaui
