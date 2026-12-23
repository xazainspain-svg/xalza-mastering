// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Theatre: the choir is the output wave, the lights close as each stage reduces, the curtain opens with the level.
#pragma once
#include "Xaza3D.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Top, 160, "TWO SPOTLIGHTS: *STAGE 1* AND *STAGE 2* DIM WHAT THEY HOLD BACK" };

struct Scene
{
    World w;
    static std::vector<Colour> keys() { return { serA, serB }; }
    float g1 = 0.0f, g2 = 0.0f, open = 0.0f;
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        g1 = ease (g1, ramp (-p.meters().gr1Db.load(), 0.0f, 8.0f), f.dt, 0.08f); g2 = ease (g2, ramp (-p.meters().gr2Db.load(), 0.0f, 8.0f), f.dt, 0.04f); open = ease (open, f.live ? 0.35f + 0.65f * f.level() : 0.0f, f.dt, 0.5f); w.begin (a, f, { .pitch = 0.24f, .yaw = 0.0f, .sway = 0.10f }); const float fl = -0.78f, X = w.ax * 1.0f; w.ground (fl, mix (scr::panel, scr::green, 0.22f), 0.55f);
        for (int k = 0; k < 2; ++k) { const float s = k == 0 ? -1.0f : 1.0f, gr = k == 0 ? g1 : g2, r = 1.35f - 0.95f * gr, al = 0.30f - 0.20f * gr; const auto col = k == 0 ? serA : serB; const V lamp { s * 2.7f, 1.02f, 0.3f }; w.set (col.withAlpha (al), 0.0f, 1.0f); const int m = 26; w.mesh (m, 2, [&] (int i, int j) { const float an = tau * (float) i / (float) m; return j == 0 ? lamp + V { 0.07f * std::sin (an), 0, 0.07f * std::cos (an) } : V { r * std::sin (an) + s * 0.25f, fl + 0.01f, 0.55f * r * std::cos (an) }; }, nullptr, true, false); w.push(); w.move ({ s * 0.25f, fl + 0.015f, 0 }); w.scale ({ r, 1, 0.55f * r }); w.set (col.withAlpha (al * 1.3f), 0.0f, 1.0f); w.plate ({}, { 0, 1, 0 }, 1.0f); w.pop(); w.set (scr::panelEdge, 0.8f); w.rod (lamp + V { s * 0.12f, 0.14f, 0 }, lamp + V { -s * 0.10f, -0.10f, 0 }, 0.10f, 0.16f); w.flare (lamp - V { s * 0.1f, 0.1f, 0 }, 0.35f, col.withAlpha (0.8f - 0.5f * gr)); }
        const int n = 34; for (int row = 0; row < 2; ++row) for (int i = 0; i < n; ++i) { const float u = 2.0f * ((float) i + 0.5f * (float) row) / (float) n - 1.0f; const auto q = (size_t) (i * 14 + row * 7); const float v = std::abs (f.outL[q]) + std::abs (f.outR[q]), h = juce::jmin (1.25f, 0.10f + 1.7f * std::sqrt (v * 0.5f)) * (1.0f - 0.6f * u * u); const V b { 2.1f * u, fl, -0.22f + 0.4f * (float) row - 0.35f * u * u }; w.set (mix (scr::green, scr::text, 0.25f + 0.3f * (float) row), 0.8f, 0.1f); w.rod (b, b + V { 0, h, 0 }, 0.042f); w.ball (b + V { 0, h + 0.05f, 0 }, 0.062f); }
        w.set (scr::red, 0.3f); for (float s : { -1.0f, 1.0f }) { const float wide = X * (0.62f - 0.30f * open); const int m = 67; w.mesh (m, 5, [&] (int i, int j) { const float u = (float) i / (float) (m - 1), e = (float) j / 4.0f; return V { s * (X - wide * u), 1.15f - (1.15f - fl - 0.02f) * e, 0.62f + 0.11f * std::sin (u * 60.0f + 0.4f * std::sin ((float) f.time + e * 2.0f)) }; }, [&] (int i, int) { const float u = (float) i / (float) (m - 1); return mix (scr::red, scr::background, 0.45f - 0.30f * std::sin (u * 60.0f)); }); }
        w.end (g); w.label (g, { -2.55f, fl, 0.5f }, juce::String (p.meters().gr1Db.load(), 1), 13.0f, serA, 0.0f, -2.0f); w.label (g, { 2.55f, fl, 0.5f }, juce::String (p.meters().gr2Db.load(), 1), 13.0f, serB, 0.0f, -2.0f);
    }
};
} // namespace xazaui
