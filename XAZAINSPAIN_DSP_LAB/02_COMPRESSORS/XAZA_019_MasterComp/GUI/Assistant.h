// The job of this plug-in: MASTER GLUE. Listens, rehearses with its own engine, sets the controls. See 00_CORE/ui/XazaAssist.h.
#pragma once
#include "XazaAssist.h"

namespace xazaui
{
struct Assistant
{
    static constexpr Job job { "MASTER GLUE", "Sets the crest control to the music, so body and peaks are each held by their own detector.", "Play the chorus of the full mix.", 10.0 };

    template <class Rehearsal> static juce::String solve (Rehearsal& r)
    {
        using namespace xaza::ear; using juce::String;
        const auto dry = r.excerpt(); std::vector<double> c;
        { const int n = (int) (dry.rate * 0.05); for (int at = 0; at + n < dry.size(); at += n) { const auto f = dry.cut (at, n); if (rms (f) > -50.0) c.push_back (crest (f)); } }
        const double own = percentile (c, 0.8), top = percentile (frames (dry, 10.0), 0.97);
        r.set ("crest", own); r.set ("ratio", 1.8); r.set ("knee", 10); r.set ("attack", 25); r.set ("peakRelease", 70); const double bpm = tempo (r.in);
        r.set ("rmsRelease", bpm > 0.0 ? std::clamp (60000.0 / bpm, 200.0, 900.0) : 400.0); r.set ("output", 0); r.set ("mix", 100);
        const double is = r.search ("threshold", top - 24.0, std::min (0.0, top + 3.0), 1.5, [&] (const Sound& s) { return grip (dry, s).mean; }); const double deep = grip (dry, r.render()).deep; r.match();
        return "Crest " + dbText (own) + " is what this mix has, so only peaks beyond it wake the fast detector. Glue: " + dbText (is) + " on average, " + dbText (deep) + " at most" + (bpm > 0.0 ? ", breathing with " + num (bpm, 0) + " BPM." : String ("."));
    }
};
} // namespace xazaui
