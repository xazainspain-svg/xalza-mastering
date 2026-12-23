// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Envelopes of the last 8 s turned on a lathe; the empty glass around the core is what the compressor took away.
#pragma once
#include "Xaza3D.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 140, "GLASS TUBE = *INPUT*, SOLID CORE = *OUTPUT*, LAST 8 SECONDS" };

struct Scene
{
    World w;
    void draw (Graphics& g, Rect a, const Frame& f, auto&)
    {
        w.begin (a, f, { .pitch = 0.30f, .yaw = 0.0f, .sway = 0.05f }); w.ground (-1.0f, mix (scr::panel, scr::text, 0.10f), 0.35f); auto turned = [&] (bool out, int n) { const int m = 120; w.mesh (n, m, [&] (int i, int j) { const auto &q = f.past[(size_t) (2 * j)], &r = f.past[(size_t) (2 * j + 1)]; const float v = out ? juce::jmax (q.out, r.out) : juce::jmax (q.in, r.in), h = 0.03f + 0.78f * std::pow (ramp (v, -48.0f, 0.0f), 1.3f), an = tau * (float) i / (float) n; return V { w.ax * 0.95f * (2.0f * (float) j / (float) (m - 1) - 1.0f), h * std::cos (an), h * std::sin (an) }; }, nullptr, true, false); };
        w.set (scr::green, 0.8f, 0.05f); turned (true, 18); w.set (serB.withAlpha (0.30f), 0.9f); turned (false, 14); w.end (g);
    }
};
} // namespace xazaui
