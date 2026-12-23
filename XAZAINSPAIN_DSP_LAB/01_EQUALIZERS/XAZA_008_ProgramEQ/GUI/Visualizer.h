// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Art deco folding fan: each pleat is a band; the tips show how far the programme curve lifted or lowered it.
#pragma once
#include "Xaza3D.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 170, "FAN OF THE OUTPUT SPECTRUM, LOW ON THE LEFT, HIGH ON THE RIGHT" };

struct Scene
{
    World w;
    void draw (Graphics& g, Rect a, const Frame& f, auto&)
    {
        w.begin (a, f, { .pitch = 0.40f, .yaw = 0.0f, .sway = 0.07f }); const float wide = w.ax * 0.47f; w.ground (-1.0f, mix (scr::panel, scr::text, 0.08f), 0.35f);
        auto at = [&] (float r, float u, float z) { const float an = -1.42f + 2.84f * u; return V { wide * r * std::sin (an), -0.98f + r * std::cos (an) * 0.98f, z }; }; auto rad = [&] (int i) { return 0.55f + 1.30f * std::pow (f.out[(size_t) juce::jlimit (0, 47, i / 2)], 0.8f); };
        w.set (scr::green, 0.7f); w.mesh (97, 5, [&] (int i, int j) { const float t = (float) j / 4.0f; return at (0.36f + (rad (i) - 0.36f) * t, (float) i / 96.0f, (i % 2 ? 0.17f : -0.17f) * (0.3f + t) - 0.3f * t); }, [&] (int i, int j) { return mix (mix (scr::green, scr::background, i % 4 < 2 ? 0.42f : 0.0f), scr::text, 0.06f * (float) j); });
        for (int i = 0; i < Frame::bands; ++i) { const float d = juce::jlimit (-1.0f, 1.0f, f.gain[(size_t) i] / 12.0f), r = rad (i * 2) + 0.08f, u = ((float) i + 0.5f) / 48.0f; w.set (d >= 0 ? serA : scr::red, 0.9f, 0.15f); w.rod (at (r, u, -0.3f), at (r + 0.035f + 0.4f * std::abs (d), u, -0.3f), 0.065f, 0.045f); }
        for (int k = 0; k < 3; ++k) { std::vector<V> c; for (int i = 0; i < 50; ++i) c.push_back (at (0.24f + 0.08f * (float) k, (float) i / 49.0f, 0.16f - 0.06f * (float) k)); w.set (serA, 1.0f); w.tube (c, 0.028f, 6); } w.set (serA, 1.0f); w.ball (at (0.06f, 0.5f, 0.1f), 0.16f); w.end (g);
    }
};
} // namespace xazaui
