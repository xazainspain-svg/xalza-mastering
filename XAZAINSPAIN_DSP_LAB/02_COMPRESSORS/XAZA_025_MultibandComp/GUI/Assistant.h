// The job of this plug-in: SET EVERY BAND. Listens, rehearses with its own engine, sets the controls. See 00_CORE/ui/XazaAssist.h.
#pragma once
#include "XazaAssist.h"

namespace xazaui
{
struct Assistant
{
    static constexpr Job job { "SET EVERY BAND", "Places the crossovers and gives every band its own threshold and times, for the same gentle hold.", "Play the loudest part.", 8.0 };

    template <class Rehearsal> static juce::String solve (Rehearsal& r)
    {
        using namespace xaza::ear; using juce::String;
        const auto dry = r.excerpt(); const auto sp = spectrum (r.in); r.set ("bands", 2); const double x[] = { 120, 900, 5000 }; for (int i = 0; i < 3; ++i) r.set ("xo" + String (i + 1), x[i]);
        r.set ("mix", 100); r.set ("output", 0); r.set ("stereo", 0); String list; const double edge[] = { 20, 120, 900, 5000, 20000 }, att[] = { 30, 20, 10, 5 }, rel[] = { 220, 160, 110, 70 };
        for (int b = 0; b < 4; ++b) { const String p = "b" + String (b + 1) + "_"; r.set (p + "on", 1); r.set (p + "solo", 0); r.set (p + "ratio", 2); r.set (p + "att", att[b]); r.set (p + "rel", rel[b]); r.set (p + "makeup", 0); const auto e = frames (band (dry, edge[b], edge[b + 1]), 10.0); r.set (p + "thr", std::min (0.0, percentile (e, 0.97) - 4.0)); }
        for (int b = 0; b < 4; ++b)
        {
            const String p = "b" + String (b + 1) + "_"; if (sp.level (edge[b], edge[b + 1]) < sp.total() - 45.0) { list << (b > 0 ? " / " : "") << "-"; continue; } const double t = r.get (p + "thr");
            const auto own = band (dry, edge[b] * (b > 0 ? 1.3 : 1.0), edge[b + 1] / 1.3);
            const double g = r.search (p + "thr", t - 14.0, std::min (0.0, t + 7.0), 2.0, [&] (const Sound& s) { return grip (own, band (s, edge[b] * (b > 0 ? 1.3 : 1.0), edge[b + 1] / 1.3)).mean; }, 4);
            r.set (p + "makeup", g * 0.9); list << (b > 0 ? " / " : "") << num (r.get (p + "thr"), 0);
        }
        const double tone = toneShift (dry, r.render()); r.match();
        return "Four bands split at 120 Hz, 900 Hz and 5 kHz, thresholds " + list + " dB: about 2 dB of hold in each. Tone moved " + dbText (tone) + " on average, loudness matched.";
    }
};
} // namespace xazaui
