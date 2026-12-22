// The job of this plug-in: MASTER IT. Listens, rehearses with its own engine, sets the controls. See 00_CORE/ui/XazaAssist.h.
#pragma once
#include "XazaAssist.h"

namespace xazaui
{
struct Assistant
{
    static constexpr Job job { "MASTER IT", "A complete first master: tone, glue, firm bass and level, ready to refine by hand.", "Play the chorus of the full mix.", 12.0 };

    template <class Rehearsal> static juce::String solve (Rehearsal& r)
    {
        using namespace xaza::ear; using juce::String;
        r.useShortPassage (2.5); const auto dry = r.excerpt(); const auto sp = spectrum (r.in); const Balance b (sp); for (int i = 1; i <= 6; ++i) r.set ("slot" + String (i), i);
        for (const char* off : { "mb_on", "sat_on", "img_on", "dyn_on", "lim_on" }) r.set (off, 0); r.set ("output", 0); struct Zone { const char* id; double a, z; };
        const Zone zones[] = { { "eq_lo_g", 45, 130 }, { "eq_lm_g", 220, 700 }, { "eq_hm_g", 1500, 4500 }, { "eq_hi_g", 7500, 14000 } };
        String eq;
        for (const auto& q : zones) { const double d = b.at (q.a, q.z), g = d < -12.0 ? 0.0 : std::clamp (-0.45 * d, -3.0, 3.0); r.set (q.id, std::abs (g) < 0.4 ? 0.0 : g); eq << (eq.isEmpty() ? "" : " / ") << (r.get (q.id) >= 0.0 ? "+" : "") << String (r.get (q.id), 1); }
        r.set ("eq_on", 1); r.set ("eq_auto", 1); const bool wide = monoLoss (band (dry, 25.0, 120.0)) > 0.2;
        if (wide) { r.set ("img_on", 1); r.set ("img_w1", 0); for (int i = 2; i <= 4; ++i) r.set ("img_w" + String (i), 100); }
        const auto base = r.render(); const double top = percentile (frames (base, 10.0), 0.97); r.set ("dyn_on", 1); r.set ("dyn_ratio", 1.8); r.set ("dyn_att", 30); r.set ("dyn_auto", 60);
        r.set ("dyn_makeup", 0); r.set ("dyn_mix", 100); const double glue = r.search ("dyn_thr", top - 20.0, std::min (0.0, top + 3.0), 1.5, [&] (const Sound& s) { return grip (base, s).mean; }, 4);
        r.set ("lim_on", 1); r.set ("lim_ceil", -1); const double is = r.search ("lim_in", -12.0, 24.0, -12.0, [] (const Sound& s) { return loudness (s); }, 5); const auto out = r.render();
        return "EQ " + eq + " dB, " + dbText (glue) + " of glue" + (wide ? ", bass to mono" : "") + ". " + String (loudness (dry), 1) + " -> " + String (is, 1) + " LUFS, true peak " + dbText (truePeak (out)) + ". The two modules it did not need (multiband, saturation) are off.";
    }
};
} // namespace xazaui
