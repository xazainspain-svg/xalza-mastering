// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Tape transport: the reels turn with the chosen speed; the output of the last seconds stands on the tape and glows where it saturates.
#pragma once
#include "Xaza3D.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 170, "THE LAST SECONDS, WRITTEN ON THE TAPE BETWEEN THE REELS" };

struct Scene
{
    World w;
    double turn = 0.0;
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        turn += f.dt * (value (p, "speed") > 0.5f ? 3.4 : 1.7); const float sat = ramp (p.meters().colourDb.load(), -56.0f, -12.0f); w.begin (a, f, { .pitch = 0.80f, .yaw = 0.0f, .sway = 0.05f }); w.ground (-0.12f, mix (scr::panel, scr::text, 0.10f), 0.2f); const float X = w.ax * 0.93f - 1.05f, R = 1.0f; const auto tape = mix (scr::green, scr::background, 0.45f);
        for (int s = 0; s < 2; ++s) { w.push(); w.move ({ s == 0 ? -X : X, 0, 0 }); w.rotY (-(float) turn * (s == 0 ? 1.0f : 1.22f)); w.set (tape, 0.4f); w.rod ({ 0, -0.02f, 0 }, { 0, 0.10f, 0 }, R * (s == 0 ? 0.86f : 0.70f)); w.set (mix (scr::text, scr::panel, 0.15f), 1.0f); w.torus ({ 0, 0.14f, 0 }, R * 0.96f, 0.045f, 44, 8); for (int k = 0; k < 3; ++k) { w.push(); w.rotY (tau * (float) k / 3.0f); w.box ({ 0.60f, 0.14f, 0 }, { 0.36f, 0.022f, 0.10f }, 0.015f); w.pop(); } w.rod ({ 0, 0.0f, 0 }, { 0, 0.20f, 0 }, 0.27f); w.set (scr::background, 0.8f); w.rod ({ 0, 0.1f, 0 }, { 0, 0.215f, 0 }, 0.10f); w.pop(); }
        const float x0 = -X + R + 0.35f, x1 = X - R - 0.35f; w.set (tape, 0.7f); w.box ({ 0, 0.02f, 0.62f }, { x1 + 0.1f, 0.012f, 0.16f }); w.quad ({ -X - 0.05f, 0.02f, 0.86f }, { x0 - 0.1f, 0.02f, 0.62f + 0.16f }, { x0 - 0.1f, 0.02f, 0.62f - 0.16f }, { -X + 0.05f, 0.02f, 0.6f }); w.quad ({ X + 0.05f, 0.02f, 0.70f }, { x1 + 0.1f, 0.02f, 0.62f + 0.16f }, { x1 + 0.1f, 0.02f, 0.62f - 0.16f }, { X - 0.05f, 0.02f, 0.5f });
        const int n = 110; for (int i = 0; i < n; ++i) { const float v = std::pow (ramp (f.past[(size_t) (Frame::histN - 2 * (n - i))].out, -48.0f, 0.0f), 1.2f), x = x0 + (x1 - x0) * (float) i / (float) (n - 1); w.set (mix (scr::green, scr::red, sat * v), 0.6f, 0.35f * sat * v); w.box ({ x, 0.02f + 0.40f * v, -0.12f }, { (x1 - x0) / (float) n * 0.32f, 0.01f + 0.40f * v, 0.30f }); }
        for (int k = -1; k <= 1; ++k) { const float x = 0.8f * (float) k; w.set (mix (scr::text, scr::panel, 0.2f), 1.0f); w.box ({ x, 0.10f, 0.92f }, { 0.24f, 0.14f, 0.14f }, 0.06f); w.set (k == 0 ? scr::red : scr::background, 0.6f, k == 0 ? 0.6f : 0.0f); w.box ({ x, 0.12f, 1.06f }, { 0.02f, 0.10f, 0.01f }); } w.end (g);
    }
};
} // namespace xazaui
