// The job of this plug-in: FULL AT LOW VOLUME. Listens, rehearses with its own engine, sets the controls. See 00_CORE/ui/XazaAssist.h.
#pragma once
#include "XazaAssist.h"

namespace xazaui
{
struct Assistant
{
    static constexpr Job job { "FULL AT LOW VOLUME", "Finds your normal playing level, so body and air come up only when the music gets quieter.", "Play from the quiet to the loud part.", 12.0 };

    template <class Rehearsal> static juce::String solve (Rehearsal& r)
    {
        using namespace xaza::ear; using juce::String;
        const auto e = sounding (frames (r.in, 400.0), 40.0); const double loud = percentile (e, 0.9), soft = percentile (e, 0.1); r.set ("reference", loud); r.set ("adapt", 100); r.set ("amount", 100);
        r.set ("body", 4); r.set ("air", 4); r.set ("presence", 0.5); r.set ("speed", 600); r.set ("levelcomp", 1); r.set ("mix", 100);
        const auto out = r.renderAll(); std::vector<bool> quiet;
        { const auto f = frames (r.in, 30.0); std::vector<double> slow; double y = f.empty() ? -60.0 : f[0]; for (double v : f) { y += (std::max (v, -70.0) - y) * 0.06; quiet.push_back (y < 0.5 * (loud + soft)); } }
        const double up = levelWhere (out, 60.0, 180.0, quiet) - levelWhere (r.in, 60.0, 180.0, quiet), at = levelWhere (out, 60.0, 180.0, quiet, false) - levelWhere (r.in, 60.0, 180.0, quiet, false);
        return "Reference " + r.text ("reference") + ", the level of your loud parts; the quiet ones lie " + dbText (loud - soft) + " below. Lows: " + signedText (up) + " in quiet moments against " + signedText (at) + " in loud ones.";
    }
};
} // namespace xazaui
