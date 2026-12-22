// The job of this plug-in: WHAT IS DIFFERENT?. Listens, rehearses with its own engine, sets the controls. See 00_CORE/ui/XazaAssist.h.
#pragma once
#include "XazaAssist.h"

namespace xazaui
{
struct Assistant
{
    static constexpr Job job { "WHAT IS DIFFERENT?", "Levels your reference with your mix and tells you in words what separates them.", "Send the reference track to the sidechain and play both.", 12.0, true };

    template <class Rehearsal> static juce::String solve (Rehearsal& r)
    {
        using namespace xaza::ear; using juce::String;
        const double a = loudness (r.in), b = loudness (r.side); r.set ("match", 0); r.set ("trim", a - b); const auto x = spectrum (r.in), y = spectrum (r.side);
        struct Zone { const char* n; double f0, f1; };
        const Zone z[] = { { "sub", 25, 60 }, { "bass", 60, 200 }, { "low mids", 200, 600 }, { "mids", 600, 2000 }, { "presence", 2000, 6000 }, { "air", 8000, 16000 } };
        std::vector<std::pair<double, String>> d;
        for (const auto& q : z) { const double v = (x.level (q.f0, q.f1) - a) - (y.level (q.f0, q.f1) - b); if (std::abs (v) > 1.5) d.push_back ({ std::abs (v), String (q.n) + " " + signedText (v) }); }
        std::sort (d.begin(), d.end(), [] (const auto& p, const auto& q) { return p.first > q.first; }); String t;
        for (size_t i = 0; i < std::min<size_t> (3, d.size()); ++i) t << (i > 0 ? ", " : "") << d[i].second;
        const double w = width (r.in) - width (r.side), c = crest (r.in) - crest (r.side);
        return "Your mix is " + dbText (std::abs (a - b)) + (a < b ? " quieter" : " louder") + " (levelled now). At equal loudness it has: " + (t.isEmpty() ? String ("the same tone within 1.5 dB") : t) + (std::abs (w) > 2.0 ? (w > 0.0 ? ", wider" : ", narrower") + String (" by ") + dbText (std::abs (w), 0) : String()) + (std::abs (c) > 1.5 ? (c > 0.0 ? ", more punch (" : ", less punch (") + dbText (std::abs (c), 0) + ")" : String()) + ".";
    }
};
} // namespace xazaui
