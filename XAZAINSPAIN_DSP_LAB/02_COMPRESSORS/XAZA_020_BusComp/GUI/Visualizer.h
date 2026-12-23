// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Metro model: a rail per region; trains carry its level and queue closer when the bus compressor pulls.
#pragma once
#include "Xaza3D.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 150, "FIVE LINES, ONE STATION: THE REDUCTION BRINGS THE TRAINS TOGETHER" };

struct Scene
{
    World w;
    float go = 0.0f, gr = 0.0f;
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        gr = ease (gr, ramp (-p.meters().gainReductionDb.load(), 0.0f, 8.0f), f.dt, 0.08f); go += f.dt * (0.05f + 0.10f * f.level()); const float edge[] = { 25, 110, 400, 1500, 5500, 20000 }; w.begin (a, f, { .pitch = 0.62f, .yaw = 0.0f, .sway = 0.05f }); w.base (-0.35f, 0.0f); const float X = w.ax * 0.95f, hub = w.ax * 0.46f;
        for (int k = 0; k < 5; ++k)
        {
            const float z0 = ((float) k - 2.0f) * 0.46f, z1 = ((float) k - 2.0f) * 0.27f; const auto col = hue (k); const float lev = Frame::mean (f.out, edge[k], edge[k + 1]); auto at = [&] (float u) { const float x = -X + 2 * X * u, t = ramp (x, hub - 2.2f, hub - 0.9f), e = t * t * (3 - 2 * t); return V { x, -0.27f, z0 + (z1 - z0) * e }; };
            std::vector<V> l; for (int i = 0; i < 60; ++i) l.push_back (at ((float) i / 59.0f)); w.set (col, 0.7f); w.tube (l, 0.055f, 8); for (int s = 0; s < 4; ++s) { const V q = at (0.06f + 0.14f * ((float) s + 0.4f * (float) (k % 2))); w.set (col, 0.7f); w.rod (q + V { 0, -0.07f, 0 }, q + V { 0, 0.03f, 0 }, 0.13f); w.set (scr::text, 0.5f); w.rod (q + V { 0, 0.02f, 0 }, q + V { 0, 0.06f, 0 }, 0.08f); }
            const float gap = 0.125f * (1.0f - 0.6f * gr); for (int t = 0; t < 4; ++t) { const float u = std::fmod (go + 0.21f * (float) k, 1.25f) - gap * (float) t; if (u <= 0.0f || u >= 0.99f || ! f.live) continue; const V q = at (u), n = at (u + 0.01f); const float L = 0.20f + 0.22f * lev, h = 0.10f + 0.12f * lev; w.push(); w.move (q + V { 0, 0.07f + h, 0 }); w.rotY (std::atan2 (-(n.z - q.z), n.x - q.x)); w.set (mix (col, scr::text, 0.75f), 0.8f); w.box ({}, { L, h, 0.11f }, 0.05f); w.set (col, 0.6f); w.box ({ 0, -h * 0.55f, 0 }, { L + 0.01f, h * 0.18f, 0.118f }); w.set (scr::background, 1.0f); w.box ({ 0, h * 0.25f, 0 }, { L * 0.82f, h * 0.24f, 0.116f }); w.pop(); }
        }
        w.set (scr::text, 0.5f); w.box ({ hub, -0.10f, -0.72f }, { 0.55f, 0.22f, 0.10f }, 0.04f); w.set (scr::text.withAlpha (0.30f), 0.9f); w.box ({ hub, 0.30f, 0 }, { 0.62f, 0.03f, 0.86f }, 0.01f); w.set (mix (scr::panelEdge, scr::text, 0.5f), 0.8f); for (float s : { -0.5f, 0.5f }) for (float z : { -0.72f, 0.78f }) w.rod ({ hub + s, -0.35f, z }, { hub + s, 0.28f, z }, 0.035f); w.end (g);
    }
};
} // namespace xazaui
