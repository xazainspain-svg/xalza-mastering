// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Tracks from low to high frequency; the recorded magnetisation of the last seconds stands on the tape and runs to the left.
#pragma once
#include "Xaza3D.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 170, "24 TRACKS OF TAPE RUNNING UNDER THE HEAD" };

struct Scene
{
    World w;
    void draw (Graphics& g, Rect a, const Frame& f, auto&)
    {
        w.begin (a, f, { .pitch = 0.66f, .yaw = 0.0f, .sway = 0.05f }); w.fog = 0.0f; const float X = w.ax * 0.93f, x1 = X - 0.9f, dx = (x1 + X) / (float) Frame::fallN, dz = 0.094f; w.set (mix (scr::panel, scr::text, 0.14f), 0.5f); w.box ({ (x1 - X) * 0.5f, -0.44f, 0 }, { (x1 + X) * 0.5f, 0.02f, 1.18f }, 0.01f); w.ground (-0.42f, scr::panel.withAlpha (0.0f));
        for (int t = 0; t < 24; ++t)
        {
            const float z = 1.09f - dz * (float) t; const auto col = hue ((23 - t) / 6); const auto b = (size_t) (2 * t + 1);
            for (int k = 0; k < Frame::fallN; ++k) { const float v = f.fall[(size_t) k][b]; if (v < 0.05f) continue; w.set (mix (scr::panel, col, 0.25f + 0.75f * unit (v * 1.15f)), 0.4f, 0.15f * v); const float h = 0.36f * v * v + 0.01f; w.box ({ x1 - dx * ((float) k + 0.5f), -0.42f + h, z }, { dx * 0.43f, h, dz * 0.40f }); }
            const float v = f.out[b]; w.set (v > 0.85f ? scr::red : col, 0.9f, 0.4f); w.rod ({ x1 + 0.40f, -0.40f, z }, { x1 + 0.40f + 0.55f * v, -0.40f, z }, 0.036f);
        }
        w.set (mix (scr::text, scr::panel, 0.15f), 1.0f); w.box ({ x1 + 0.12f, 0.06f, 0 }, { 0.13f, 0.40f, 1.25f }, 0.08f); w.set (scr::red, 0.5f, 0.6f); w.box ({ x1 - 0.015f, 0.0f, 0 }, { 0.01f, 0.30f, 1.12f }); w.end (g);
    }
};
} // namespace xazaui
