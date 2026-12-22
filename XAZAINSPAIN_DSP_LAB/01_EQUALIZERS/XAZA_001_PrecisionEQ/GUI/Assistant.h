// The job of this plug-in: FIND THE PROBLEMS. Listens, rehearses with its own engine, sets the controls. See 00_CORE/ui/XazaAssist.h.
#pragma once
#include "XazaAssist.h"

namespace xazaui
{
struct Assistant
{
    static constexpr Job job { "FIND THE PROBLEMS", "Finds the build-ups that make a sound boxy, nasal or harsh and cuts up to four of them.", "Play the busiest part.", 8.0 };

    template <class Rehearsal> static juce::String solve (Rehearsal& r)
    {
        using namespace xaza::ear; using juce::String;
        const auto found = bumps (spectrum (r.in), 110.0, 10000.0, 4.0, 4);
        if (found.empty()) return "No build-up stands out by more than 4 dB. This sound does not need corrective cuts.";
        String list; int next = 24;
        for (const auto& b : found)
        {
            auto id = [] (int band, const char* what) { return "b" + String (band) + "_" + what; };
            int use = 0;
            for (int i = 1; i <= 24; ++i) if (r.get (id (i, "on")) > 0.5 && r.get (id (i, "type")) < 0.5 && r.get (id (i, "gain")) < 0.0 && std::abs (std::log2 (r.get (id (i, "freq")) / b.hz)) < 0.17) use = i;
              // already cut there: adjust that band
            while (use == 0 && next > 0) { if (r.get (id (next, "on")) < 0.5) use = next; --next; }
            if (use == 0) break;
            const double cut = -std::clamp (b.excess * 0.6, 2.0, 7.0);
            for (const auto& [what, v] : { std::pair ("type", 0.0), std::pair ("freq", b.hz), std::pair ("gain", cut), std::pair ("q", b.q), std::pair ("route", 0.0), std::pair ("dyn", 0.0), std::pair ("reso", 0.0), std::pair ("track", 0.0), std::pair ("on", 1.0) }) r.set (id (use, what), v);
            list << (list.isEmpty() ? "" : ", ") << hzText (b.hz) << " " << signedText (cut);
        }
        return "Cut the build-ups at " + list + ". Each one stuck out by " + dbText (found.back().excess) + " or more.";
    }
};
} // namespace xazaui
