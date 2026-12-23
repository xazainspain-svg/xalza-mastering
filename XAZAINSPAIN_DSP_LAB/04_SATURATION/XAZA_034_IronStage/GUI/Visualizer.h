// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Two poles driven by left and right; each needle turns to the field and stands up with it. The core reddens when it saturates.
#pragma once
#include "Xaza3D.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 160, "IRON NEEDLES ALIGN WITH THE FIELD OF THE CORE" };

struct Scene
{
    World w;
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        const float lev = f.level(), sat = ramp (p.meters().colourDb.load(), -60.0f, -14.0f), s = std::sin ((float) f.time * 3.0f); const float l = lev * (1.0f - f.balance * 2.0f), r = lev * (1.0f + f.balance * 2.0f); w.begin (a, f, { .pitch = 0.70f, .yaw = 0.0f, .sway = 0.05f }); w.ground (-0.45f, mix (scr::panel, scr::text, 0.12f), 0.0f); const float P = w.ax * 0.28f;
        const float d = 0.245f; int row = 0; for (float z = -1.35f; z < 1.3f; z += d, ++row) for (float x = -w.ax * 0.98f + (row % 2 ? d * 0.5f : 0.0f); x < w.ax * 0.98f; x += d)
        {
            const float ax = x + P, bx = P - x, da = 1.0f / (ax * ax + z * z + 0.08f), db = 1.0f / (bx * bx + z * z + 0.08f); if ((std::abs (ax) < 0.42f || std::abs (bx) < 0.42f) && std::abs (z) < 0.46f) continue; const float fx = l * ax * da + r * bx * db, fz = l * z * da - r * z * db + 0.05f * s * std::sin (x), m = std::sqrt (fx * fx + fz * fz) + 1.0e-6f, q = unit (m * 0.95f), k = (0.045f + 0.075f * q) / m; w.set (mix (mix (scr::panelEdge, scr::text, 0.35f), scr::green, q), 0.9f); const V c { x, -0.42f + 0.05f * q, z }, e { fx * k, 0.16f * q * q, fz * k }; w.rod (c - e, c + e, 0.012f + 0.014f * q, 0.004f, false);
        }
        for (int k = 0; k < 2; ++k) { const float x = k == 0 ? -P : P; w.set (mix (mix (scr::panelEdge, scr::text, 0.4f), scr::red, sat), 0.8f, 0.5f * sat); w.box ({ x, -0.05f, 0 }, { 0.22f, 0.42f, 0.22f }, 0.04f); w.set (hue (k + 1), 0.9f); for (int c = 0; c < 6; ++c) w.torus ({ x, -0.32f + 0.105f * (float) c, 0 }, 0.31f, 0.05f, 26, 7); } w.set (mix (mix (scr::panelEdge, scr::text, 0.4f), scr::red, sat), 0.8f, 0.5f * sat); w.box ({ 0, 0.44f, 0 }, { P + 0.22f, 0.10f, 0.22f }, 0.04f); w.end (g);
    }
};
} // namespace xazaui
