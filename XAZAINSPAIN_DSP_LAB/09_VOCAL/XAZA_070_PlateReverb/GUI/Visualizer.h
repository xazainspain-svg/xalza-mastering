// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Chladni figure on a hanging plate: the strongest region of the sound chooses the pattern; the sand jumps with the level and settles as the plate rings out.
#pragma once
#include "Xaza3D.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Right, 220, "SAND ON THE PLATE GATHERS WHERE THE STEEL STANDS STILL" };

struct Scene
{
    World w;
    std::vector<Pt> sand; juce::Random rnd { 70 }; float n = 3.0f, m = 2.0f, ringOut = 0.0f;
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        const auto s = p.settings(); if (sand.empty()) for (int i = 0; i < 1300; ++i) sand.push_back ({ rnd.nextFloat(), rnd.nextFloat() }); int top = 8; for (int i = 4; i < 44; ++i) if (f.out[(size_t) i] > f.out[(size_t) top]) top = i; n = ease (n, (float) (2 + top / 8), f.dt, 0.6f); m = ease (m, (float) (1 + (top * 3 / 7) % 5) + 0.02f, f.dt, 0.6f); const float lev = ramp (p.wetLevelDb(), -54.0f, -6.0f); ringOut = lev > ringOut ? lev : ease (ringOut, lev, f.dt, juce::jmax (0.05f, s.decaySec * 0.4f)); const float pi = tau * 0.5f; auto field = [&] (Pt c) { return std::cos (n * pi * c.x) * std::cos (m * pi * c.y * 1.4f) - std::cos (m * pi * c.x) * std::cos (n * pi * c.y * 1.4f); };
        w.begin (a, f, { .pitch = 0.92f, .yaw = 0.0f, .sway = 0.15f, .size = 0.90f }); w.base (-0.75f, 0.15f); const float X = 0.74f, D = juce::jmin (1.30f, w.ay * 0.80f), shake = std::sin ((float) f.time * 60.0f); auto bend = [&] (float u, float v) { return 0.05f * ringOut * shake * field ({ u, v }); };
        w.set (mix (scr::panel, scr::text, 0.38f), 1.0f); w.mesh (30, 42, [&] (int i, int j) { const float u = (float) i / 29.0f, v = (float) j / 41.0f; return V { X * (2 * u - 1), bend (u, v), D * (1 - 2 * v) }; }, nullptr); w.set (mix (scr::panel, scr::text, 0.55f), 0.9f); for (float q : { -1.0f, 1.0f }) { w.box ({ q * X, -0.02f, 0 }, { 0.018f, 0.03f, D }); w.box ({ 0, -0.02f, q * D }, { X, 0.03f, 0.018f }); }
        w.set (mix (scr::text, scr::panelEdge, 0.3f), 0.9f); for (int k = 0; k < 4; ++k) { const float x = (k % 2 ? 1.0f : -1.0f) * (X - 0.04f), z = (k < 2 ? 1.0f : -1.0f) * (D - 0.04f); std::vector<V> q; for (int i = 0; i <= 44; ++i) { const float u = (float) i / 44.0f, an = u * tau * 7.0f; q.push_back ({ x + 0.045f * std::sin (an), 0.01f + 0.62f * u + 0.02f * ringOut * shake * (1.0f - u), z + 0.045f * std::cos (an) }); } w.tube (q, 0.011f, 5); w.ball ({ x, 0.66f, z }, 0.045f); }
        const auto dark = mix (serA, scr::background, 0.35f); for (auto& c : sand) { const float v = field (c), kick = (0.004f + 0.05f * ringOut) * juce::jmin (1.0f, std::abs (v)); Pt t (juce::jlimit (0.01f, 0.99f, c.x + kick * (rnd.nextFloat() * 2.0f - 1.0f)), juce::jlimit (0.01f, 0.99f, c.y + kick * (rnd.nextFloat() * 2.0f - 1.0f))); if (std::abs (field (t)) < std::abs (v) || rnd.nextFloat() < 0.10f * ringOut) c = t; const float x = X * (2 * c.x - 1), z = D * (1 - 2 * c.y), y = bend (c.x, c.y) + 0.012f + 0.22f * ringOut * std::abs (v) * rnd.nextFloat(); w.hair ({ x, y, z }, { x, y + 0.022f, z }, 2.2f, rnd.nextFloat() < 0.3f ? dark : serA); } w.end (g);
    }
};
} // namespace xazaui
