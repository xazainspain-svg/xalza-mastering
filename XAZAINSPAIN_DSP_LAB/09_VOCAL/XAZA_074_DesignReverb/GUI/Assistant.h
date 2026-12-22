// The job of this plug-in: COPY THIS ROOM. Listens, rehearses with its own engine, sets the controls. See 00_CORE/ui/XazaAssist.h.
#pragma once
#include "XazaAssist.h"

namespace xazaui
{
struct Assistant
{
    static constexpr Job job { "COPY THIS ROOM", "Hears the natural decay of a recording and builds the same room for your dry tracks.", "Play a recording made in the room, with claps or stops.", 12.0 };

    template <class Rehearsal> static juce::String solve (Rehearsal& r)
    {
        using namespace xaza::ear; using juce::String;
        const double low = decayTime (band (r.in, 80.0, 300.0)), mid = decayTime (band (r.in, 500.0, 2000.0)), high = decayTime (band (r.in, 4500.0, 12000.0));
        if (mid <= 0.0) return "I found no free decay to measure. Play a passage where the sound stops: claps, snare hits or the end of a phrase.";
        auto ratio = [&] (double t) { return t > 0.0 ? std::clamp (t / mid, 0.25, 4.0) : 1.0; };
        r.set ("decay", mid); r.set ("midMul", 1); r.set ("lowMul", ratio (low)); r.set ("lowFreq", 250); r.set ("highMul", low > 0.0 || high > 0.0 ? ratio (high) : 0.7); r.set ("highFreq", 5000);
        r.set ("space", std::clamp (30.0 + 25.0 * std::log2 (mid / 0.5), 5.0, 100.0)); r.set ("predelay", std::clamp (mid * 12.0, 0.0, 40.0)); r.set ("freeze", 0);
        return "The room dies in " + String (mid, 2) + " s" + (low > 0.0 ? ", lows " + String (low, 2) + " s" : String()) + (high > 0.0 ? ", highs " + String (high, 2) + " s" : String()) + ". The reverb now has those times. Put it on the dry track and raise Mix until both sit in the same place.";
    }
};
} // namespace xazaui
