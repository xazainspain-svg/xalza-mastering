// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Lava lamp with real volume: seven drops, one per region of the output spectrum, melt into each other.
#pragma once
#include "Xaza3D.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Right, 210, "LAVA: DRIVE HEATS IT, MORPH CHANGES ITS SHAPE, LEVEL MAKES IT RISE" };

struct Scene
{
    World w;
    float h[7] {}; double t = 0.0;
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        t += f.dt * (0.35 + 0.9 * f.level()); const float morph = unit (value (p, "morph") * 0.01f), heat = ramp (value (p, "drive"), 0.0f, 24.0f); w.begin (a, f, { .pitch = 0.16f, .yaw = 0.0f, .sway = 0.5f }); const float low = -juce::jmin (1.95f, w.ay * 0.86f), H = juce::jmin (2.9f, w.ay * 1.30f), y0 = low + 0.42f; w.ground (low, mix (scr::panel, scr::text, 0.10f), 0.4f); V c[8]; float r[8];
        for (int k = 0; k < 7; ++k) { h[k] = ease (h[k], Frame::mean (f.out, Frame::hz (6.5f * (float) k), Frame::hz (6.5f * (float) k + 6.0f)), f.dt, 0.3f); const float s = 0.5f + 0.5f * std::sin ((float) t * (0.5f + 0.09f * (float) k) + 1.9f * (float) k); c[k] = { 0.20f * std::sin ((float) t * 0.37f * (1.0f + 0.2f * (float) k) + 2.4f * (float) k), y0 + H * (0.10f + 0.76f * s * (0.35f + 0.65f * h[k])), 0.20f * std::cos ((float) t * 0.31f * (1.0f + 0.2f * (float) k) + 1.1f * (float) k) }; r[k] = 0.13f + 0.20f * h[k]; } c[7] = { 0, y0 - 0.12f, 0 }; r[7] = 0.44f;
        const float pw = 1.0f + 1.6f * (1.0f - morph); auto field = [&] (V q) { float s = 0.0f; for (int k = 0; k < 8; ++k) { const V d = q - c[k]; const float e = r[k] * r[k] / (dotOf (d, d) + 1.0e-4f); s += pw < 1.02f ? e : std::pow (e, pw); } return s; }; const auto cold = mix (scr::red, serA, 0.15f), hot = mix (serA, juce::Colours::white, 0.25f * heat);
        for (int k = 0; k < 8; ++k) { w.set (scr::red, 0.9f, 0.2f + 0.35f * heat); const int nu = 20, nv = 13; w.mesh (nu, nv, [&] (int i, int j) { const float an = tau * (float) i / (float) nu, b = 3.14159f * (float) j / (float) (nv - 1); const V d { std::sin (b) * std::sin (an), std::cos (b), std::sin (b) * std::cos (an) }; float lo = r[k] * 0.9f, hi = r[k] * 2.1f; for (int q = 0; q < 6; ++q) { const float m = 0.5f * (lo + hi); (field (c[k] + d * m) > 1.0f ? lo : hi) = m; } V e = c[k] + d * lo; const float lim = 0.50f; const float rr = std::sqrt (e.x * e.x + e.z * e.z); if (rr > lim) { e.x *= lim / rr; e.z *= lim / rr; } e.y = juce::jmax (e.y, y0 - 0.02f); return e; }, [&] (int, int j) { const float y = c[k].y + r[k] * std::cos (3.14159f * (float) j / (float) (nv - 1)); return mix (hot, cold, ramp (y, y0, y0 + H * 0.8f)); }, true, false); }
        w.flare ({ 0, y0 + 0.2f, 0 }, 1.0f, scr::red.withAlpha (0.15f + 0.35f * heat)); w.set (scr::text.withAlpha (0.11f), 1.0f); w.lathe ({ 0, y0, 0 }, { { 0.60f, 0.0f }, { 0.66f, H * 0.2f }, { 0.65f, H * 0.4f }, { 0.55f, H * 0.7f }, { 0.40f, H } }, 34);
        w.set (mix (scr::panelEdge, scr::text, 0.45f), 1.0f); w.lathe ({ 0, low, 0 }, { { 0.72f, 0.0f }, { 0.70f, 0.05f }, { 0.44f, 0.22f }, { 0.62f, 0.42f }, { 0.0f, 0.42f } }, 34); w.lathe ({ 0, y0 + H, 0 }, { { 0.42f, 0.0f }, { 0.40f, 0.06f }, { 0.26f, 0.24f }, { 0.0f, 0.26f } }, 30); w.end (g);
    }
};
} // namespace xazaui
