// The job of this plug-in: SOLID LOWS, WIDE HIGHS. Listens, rehearses with its own engine, sets the controls. See 00_CORE/ui/XazaAssist.h.
#pragma once
#include "XazaAssist.h"

namespace xazaui
{
struct Assistant
{
    static constexpr Job job { "SOLID LOWS, WIDE HIGHS", "Shapes the width like a finished record: firm at the bottom, opening towards the top.", "Play the full mix.", 8.0 };

    template <class Rehearsal> static juce::String solve (Rehearsal& r)
    {
        using namespace xaza::ear; using juce::String;
        const double f[] = { 130, 900, 5000 }; for (int i = 0; i < 3; ++i) r.set ("f" + String (i + 1), f[i]);
        const double a[] = { 0, 160, 1100, 6000 }, b[] = { 110, 750, 4300, 0 }, goal[] = { -26, -13, -9, -7 }; for (int i = 1; i <= 4; ++i) { r.set ("w" + String (i), 100); r.set ("a" + String (i), 0); }
        r.set ("output", 0); const auto dry = r.render(); String was, now; double got[4] {};
        for (int i = 0; i < 4; ++i)
        {
            const double w0 = width (band (dry, a[i], b[i])); auto m = [&] (const Sound& s) { return width (band (s, a[i], b[i])); }; const String n (i + 1);
            if (i == 0 ? w0 <= goal[0] : std::abs (w0 - goal[i]) < 1.5) got[i] = w0;
            else if (i > 0 && w0 < -24.0) got[i] = r.search ("a" + n, 0.0, 100.0, goal[i], m, 5); else got[i] = r.search ("w" + n, 0.0, 200.0, goal[i], m, 5);
            was << (i > 0 ? " / " : "") << (w0 < -50.0 ? String ("mono") : num (w0, 0)); now << (i > 0 ? " / " : "") << (got[i] < -50.0 ? String ("mono") : num (got[i], 0));
        }
        return "Sides against centre in the four bands, dB: " + was + " before, " + now + " now. In mono the mix loses " + dbText (monoLoss (r.render())) + " (" + dbText (monoLoss (dry)) + " before).";
    }
};
} // namespace xazaui
