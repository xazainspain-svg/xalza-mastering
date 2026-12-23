// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Chequered cloth: ripples travel from the pole with the output envelope. On the right, the last seconds as lanes that end at the ceiling.
#pragma once
#include "Xaza3D.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 160, "THE FLAG WAVES WITH THE OUTPUT, THE LAP TIMES ARE THE LAST PEAKS" };

struct Scene
{
    World w;
    double t = 0.0;
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        t += f.dt * (1.5 + 5.0 * f.level()); w.begin (a, f, { .pitch = 0.32f, .yaw = 0.0f, .sway = 0.07f, .lift = -0.05f, .size = 0.88f }); w.base (-0.98f, 0.35f); const float x0 = -w.ax * 0.93f, L = w.ax * 0.95f; const int nx = 27, ny = 9; const juce::Colour pale (0xfff4f4f0), dark (0xff16181c); auto at = [&] (int x, int y) { const float u = (float) x / 26.0f, v = (float) y / 8.0f, e = ramp (f.ago (0.6f * u).out, -48.0f, 0.0f), s = u * (0.25f + 0.75f * e), q = u * 11.0f - (float) t * 2.0f + v * 0.7f; return V { x0 + L * u * (0.97f - 0.03f * s), 0.78f - 1.35f * v + 0.10f * s * std::sin (q * 0.7f), 0.42f * s * std::sin (q) }; };
        V q[27][9]; for (int y = 0; y < ny; ++y) for (int x = 0; x < nx; ++x) q[x][y] = at (x, y); for (int y = 0; y < ny - 1; ++y) for (int x = 0; x < nx - 1; ++x) { w.set ((x + y) % 2 ? pale : dark, 0.5f); w.quad (q[x][y + 1], q[x + 1][y + 1], q[x + 1][y], q[x][y]); } w.set (mix (scr::text, scr::panel, 0.1f), 1.0f); w.rod ({ x0 - 0.04f, -0.98f, 0 }, { x0 - 0.04f, 0.92f, 0 }, 0.04f); w.set (scr::red, 1.0f); w.ball ({ x0 - 0.04f, 0.92f, 0 }, 0.09f);
        const float r0 = w.ax * 0.12f, W = w.ax * 0.70f; const int lanes = 7; float best[7]; for (int k = 0; k < lanes; ++k) { best[k] = -90.0f; for (int i = 0; i < 30; ++i) best[k] = juce::jmax (best[k], f.past[(size_t) (Frame::histN - 1 - k * 30 - i)].out); const float z = 0.95f - 0.36f * (float) k, e = W * ramp (best[k], -36.0f, 0.0f); w.set (k == 0 ? scr::red : mix (scr::text, scr::panel, 0.08f * (float) k), 0.6f, k == 0 ? 0.2f : 0.0f); if (e > 0.02f) w.box ({ r0 + e * 0.5f, -0.86f, z }, { e * 0.5f, 0.10f, 0.12f }, 0.03f); }
        const float cx = r0 + W * ramp (value (p, "ceiling"), -36.0f, 0.0f) + 0.06f; for (int z = 0; z < 18; ++z) for (int c = 0; c < 2; ++c) { w.set ((z + c) % 2 ? pale : dark, 0.3f); w.box ({ cx + 0.07f * (float) c, -0.96f, 1.08f - 0.14f * (float) z }, { 0.035f, 0.02f, 0.07f }); } w.set (scr::red, 0.7f); for (float z : { -1.40f, 1.18f }) w.rod ({ cx + 0.035f, -0.98f, z }, { cx + 0.035f, 0.10f, z }, 0.03f); w.box ({ cx + 0.035f, 0.12f, -0.11f }, { 0.035f, 0.09f, 1.32f }, 0.02f); w.end (g);
        for (int k = 0; k < lanes; k += 2) w.label (g, { r0 + W + 0.55f, -0.86f, 0.95f - 0.36f * (float) k }, best[k] < -80.0f ? "-" : juce::String (best[k], 1), 11.0f, k == 0 ? scr::red : scr::text);
    }
};
} // namespace xazaui
