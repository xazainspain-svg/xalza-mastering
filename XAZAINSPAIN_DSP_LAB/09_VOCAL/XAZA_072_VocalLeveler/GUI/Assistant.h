// The job of this plug-in: VOICE READY TO MIX. Listens, rehearses with its own engine, sets the controls. See 00_CORE/ui/XazaAssist.h.
#pragma once
#include "XazaAssist.h"

namespace xazaui
{
struct Assistant
{
    static constexpr Job job { "VOICE READY TO MIX", "Sets the gate between breath and first word, evens the level and leaves it at -18 LUFS.", "Play a verse, with a pause in it.", 12.0 };

    template <class Rehearsal> static juce::String solve (Rehearsal& r)
    {
        using namespace xaza::ear; using juce::String;
        r.useWholeTake(); const auto dry = r.excerpt(); const auto e = frames (r.in, 30.0);
        const double floor = std::max (-75.0, percentile (e, 0.05)), soft = percentile (sounding (e, 28.0), 0.1), was = spread (dry, 100.0); const bool pause = soft - floor > 14.0;
        r.set ("gate", pause ? std::clamp (floor + 0.45 * (soft - floor), -80.0, -20.0) : -80.0); r.set ("makeup", 1); r.set ("ceiling", -1); r.set ("output", 0); r.set ("schpf", 1); r.set ("release", 1);
        const double is = r.search ("comp", 0.0, 100.0, was * 0.6, [] (const Sound& s) { return spread (s, 100.0); });
        for (int i = 0; i < 2; ++i) r.set ("output", r.get ("output") - 18.0 - loudness (r.render()));
        return (pause ? "Gate " + r.text ("gate") + ", between your pauses (" + (floor < -74.0 ? String ("silence") : dbText (floor, 0)) + ") and your softest words (" + dbText (soft, 0) + ")" : String ("Gate off: I heard no clean pause")) + ". Compression " + r.text ("comp") + ": level swings " + dbText (was) + " -> " + dbText (is) + ". Voice at " + String (loudness (r.render()), 1) + " LUFS.";
    }
};
} // namespace xazaui
