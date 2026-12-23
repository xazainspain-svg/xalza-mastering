// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Cabinet with two drivers; cone excursion follows the level of M and of S, the surround lights up with the tube colour.
#pragma once
#include "Xaza3D.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 170, "TWO SPEAKER CONES: THE *MID* AND THE *SIDE* PUSH THE AIR" };

struct Scene
{
    World w;
    static std::vector<Colour> keys() { return { scr::green, serB }; }
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        const float heat = ramp (p.meters().colourDb.load(), -60.0f, -14.0f); w.begin (a, f, { .pitch = 0.16f, .yaw = 0.0f, .sway = 0.28f, .size = 0.93f }); w.base (-1.0f, 0.4f);
        w.set (mix (scr::panelEdge, scr::background, 0.35f), 0.35f); w.box ({ 0, 0, -0.95f }, { 4.1f, 0.98f, 0.52f }, 0.08f); w.set (mix (scr::panelEdge, scr::text, 0.3f), 0.8f); for (float x : { -0.35f, 0.0f, 0.35f }) w.rod ({ x, -0.55f, -0.45f }, { x, -0.55f, -0.32f }, 0.10f); w.set (scr::background, 0.0f); w.rod ({ 0, 0.25f, -0.44f }, { 0, 0.25f, -0.42f }, 0.34f);
        for (int s = 0; s < 2; ++s)
        {
            const auto col = s == 0 ? scr::green : serB; const float lev = ramp (dbOf (s == 0 ? f.mid * f.mid : f.side * f.side), -54.0f, -10.0f), push = 0.20f * lev * std::sin ((float) f.time * 40.0f); w.push(); w.move ({ s == 0 ? -2.2f : 2.2f, 0, -0.05f }); w.rotX (halfPi);
            w.set (mix (scr::panelEdge, scr::text, 0.45f), 0.9f); w.lathe ({}, { { 0.93f, -0.42f }, { 0.93f, 0.05f }, { 0.82f, 0.05f } }, 44); w.set (mix (mix (scr::panelEdge, scr::background, 0.3f), scr::red, heat), 0.7f, 0.6f * heat); w.torus ({ 0, 0.05f + push * 0.5f, 0 }, 0.76f, 0.075f, 44, 10); w.set (mix (scr::background, col, 0.30f + 0.4f * lev), 0.5f); w.lathe ({ 0, push, 0 }, { { 0.70f, 0.04f }, { 0.55f, -0.10f }, { 0.40f, -0.20f }, { 0.25f, -0.27f } }, 44); w.set (col, 1.0f); w.lathe ({ 0, push - 0.24f, 0 }, { { 0.27f, 0.0f }, { 0.23f, 0.09f }, { 0.13f, 0.155f }, { 0.0f, 0.18f } }, 32);
            w.set (scr::text, 0.9f); for (int k = 0; k < 8; ++k) { const float an = tau * (float) k / 8.0f; w.ball ({ 0.875f * std::sin (an), 0.05f, 0.875f * std::cos (an) }, 0.03f); } for (int k = 1; k < 4; ++k) { std::vector<V> c; const float u = std::fmod ((float) f.time * 1.6f + (float) k / 3.0f, 1.0f); for (int i = 0; i < 40; ++i) { const float an = tau * (float) i / 40.0f; c.push_back ({ (0.75f + 0.35f * u) * std::sin (an), 0.15f + 1.4f * u, (0.75f + 0.35f * u) * std::cos (an) }); } w.wire (c, 2.0f, col.withAlpha (0.6f * lev * (1.0f - u)), true); } w.pop();
        }
        w.end (g); w.label (g, { -3.7f, 0, 0 }, "MID", 15.0f, scr::green, -34.0f); w.label (g, { 3.7f, 0, 0 }, "SIDE", 15.0f, serB, 36.0f);
    }
};
} // namespace xazaui
