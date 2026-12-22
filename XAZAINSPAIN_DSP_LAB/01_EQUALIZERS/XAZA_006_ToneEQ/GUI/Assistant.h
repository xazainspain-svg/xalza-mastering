// The job of this plug-in: BALANCE THE FOUR ZONES. Listens, rehearses with its own engine, sets the controls. See 00_CORE/ui/XazaAssist.h.
#pragma once
#include "XazaAssist.h"

namespace xazaui
{
struct Assistant
{
    static constexpr Job job { "BALANCE THE FOUR ZONES", "Moves lows, low mids, high mids and highs gently towards the balance of a finished mix.", "Play the full mix.", 10.0 };

    template <class Rehearsal> static juce::String solve (Rehearsal& r)
    {
        using namespace xaza::ear; using juce::String;
        struct Zone { double f, a, b; }; const Zone z[] = { { 100, 45, 160 }, { 400, 220, 700 }, { 2500, 1300, 4500 }, { 9000, 7000, 14000 } };
        const char* names[] = { "lows", "low mids", "high mids", "highs" };
        const auto sp = spectrum (r.in); const Balance was (sp); String list; double off = 0, now = 0;
        for (int i = 0; i < 4; ++i)
        {
            const String b = "b" + String (i + 1); const double d = was.at (z[i].a, z[i].b), g = d < -12.0 ? 0.0 : std::clamp (-0.55 * d, -4.0, 4.0);   // a zone with nothing in it stays empty
             off += std::abs (d) / 4;
            r.set (b + "Freq", z[i].f); r.set (b + "Width", 1.7); r.set (b + "Route", 0); r.set (b + "Gain", std::abs (g) < 0.4 ? 0.0 : g); r.set (b + "On", 1);
            if (std::abs (g) >= 0.4) list << (list.isEmpty() ? "" : ", ") << names[i] << " " << signedText (g);
        }
        r.set ("b1Shape", 1); r.set ("b4Shape", 1); r.set ("autoGain", 1); if (list.isEmpty()) return "The four zones are already within a decibel or so of a finished mix. No change needed.";
        const auto s2 = spectrum (r.renderAll()); const Balance is (s2); for (const auto& q : z) now += std::abs (is.at (q.a, q.b)) / 4;
        return "Moved " + list + ". Average distance to a typical finished mix: " + dbText (off) + " before, " + dbText (now) + " now.";
    }
};
} // namespace xazaui
