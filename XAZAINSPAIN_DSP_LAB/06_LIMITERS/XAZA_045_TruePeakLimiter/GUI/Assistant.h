// The job of this plug-in: STREAMING MASTER. Listens, rehearses with its own engine, sets the controls. See 00_CORE/ui/XazaAssist.h.
#pragma once
#include "XazaAssist.h"

namespace xazaui
{
struct Assistant
{
    static constexpr Job job { "STREAMING MASTER", "Takes the track to -14 LUFS with true peaks under -1 dB, what most streaming services play back.", "Play the loudest chorus.", 12.0 };

    template <class Rehearsal> static juce::String solve (Rehearsal& r)
    {
        using namespace xaza::ear; using juce::String;
        const double was = loudness (r.excerpt()); r.set ("ceiling", -1); r.set ("match", 0); r.set ("os", 2); r.set ("lookahead", 3); r.set ("adaptive", 60);
        const double is = r.search ("input", -12.0, 24.0, -14.0, [] (const Sound& s) { return loudness (s); }, 7); const auto out = r.render();
        const double work = std::max (0.0, peak (r.excerpt()) + r.get ("input") + 1.0);
        return "Input " + signedText (r.get ("input")) + ": " + String (was, 1) + " -> " + String (is, 1) + " LUFS, true peak " + dbText (truePeak (out), 2) + ". The limiter takes " + dbText (work) + (work > 6.0 ? " off the peaks: that is a lot, tame them earlier with a clipper or compressor." : " at most, so the hits survive.");
    }
};
} // namespace xazaui
