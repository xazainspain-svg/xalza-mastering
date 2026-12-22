// The job of this plug-in: MEASURE MY ROOM. Listens, rehearses with its own engine, sets the controls. See 00_CORE/ui/XazaAssist.h.
#pragma once
#include "XazaAssist.h"

namespace xazaui
{
struct Assistant
{
    static constexpr Job job { "MEASURE MY ROOM", "Plays noise for 12 seconds, listens with your microphone and builds the correction of your speakers.", "On a track with a measurement mic as input, monitoring on, mic at your seat.", 12.0, false, 0.05f };

    template <class Rehearsal> static juce::String solve (Rehearsal& r)
    {
        using namespace xaza::ear; using juce::String;
        const auto heard = r.in.cut ((int) (2.0 * r.in.rate), r.in.size()); const auto sp = spectrum (heard, 15); auto lev = [&] (double f) { return sp.around (f, 1.0 / 6.0); }; double ref = 0; int n = 0;
        for (double f = 400.0; f < 3000.0; f *= 1.122, ++n) ref += lev (f); ref /= n;
        double lo = 20.0, hi = 20000.0; for (double f = 20.0; f < 200.0; f *= 1.122) if (lev (f) - ref > -10.0) { lo = f; break; }
        for (double f = 20000.0; f > 4000.0; f /= 1.122) if (lev (f) - ref > -10.0) { hi = f; break; } double worst = 0, at = 0;
        for (double f = 20.0; f <= 20000.0; f *= 1.0595) { const double v = lev (f) - ref; r.memo << String (f, 1) << " " << String (v, 2) << "\n"; if (f > lo && f < std::min (hi, 500.0) && std::abs (v) > std::abs (worst)) { worst = v; at = f; } }
        r.set ("enabled", 1); r.set ("amount", 100); r.set ("low", lo); r.set ("high", hi); r.set ("maxboost", 3); r.set ("maxcut", 12); r.set ("safegain", 1); r.set ("smoothing", 1);
        return "Measured. Your speakers reach from " + hzText (lo) + " to " + hzText (hi) + "; the biggest error of the room is " + signedText (worst) + " at " + hzText (at) + ". The correction is loaded: now move this plug-in to your monitoring output.";
    }

    /** Message thread, after the work: the measured curve goes into the plug-in. */
    template <class Processor, class Rehearsal> static void finish (Processor& p, Rehearsal& r) { if (r.memo.isNotEmpty()) p.loadMeasurementText (r.memo, "Room measured with " + juce::String ("MEASURE MY ROOM")); }
};
} // namespace xazaui
