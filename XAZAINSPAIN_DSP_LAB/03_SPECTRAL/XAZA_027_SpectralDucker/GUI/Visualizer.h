// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// The water level is the main spectrum; every duck floats on its region and goes under by the cut applied there.
#pragma once
#include "Xaza3D.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 160, "DUCKS ON THE POND: THEY DIVE IN THE BANDS WHERE THE GUIDE SIGNAL ENTERS" };

struct Scene
{
    World w;
    float d[9] {}, y[9] {};
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        const int n = juce::jmax (1, p.engine.numBandsUsed.load()); w.begin (a, f, { .pitch = 0.36f, .yaw = 0.0f, .sway = 0.05f }); auto surface = [&] (float x, float z) { const float b = 47.0f * unit (0.5f + 0.5f * x / w.ax); float s = 0; for (int k = -2; k <= 2; ++k) s += Frame::at (f.out, b + (float) k); return -0.72f + 0.16f * s + 0.035f * std::sin (x * 3.1f + (float) f.time * 2.2f + z) + 0.03f * std::sin (z * 4.0f - (float) f.time * 1.7f + x); };
        for (int k = 0; k < 9; ++k)
        {
            const float x = w.ax * 0.94f * (((float) k + 0.5f) / 4.5f - 1.0f), z = k % 2 ? -0.35f : 0.25f; float cut = 0.0f; for (int i = k * n / 9; i < juce::jmax (k * n / 9 + 1, (k + 1) * n / 9) && i < n; ++i) cut = juce::jmin (cut, p.engine.cutDb[(size_t) i].load()); d[k] = ease (d[k], ramp (-cut, 0.2f, 12.0f), f.dt, 0.08f); y[k] = ease (y[k], surface (x, z), f.dt, 0.12f);
            w.push(); w.move ({ x, y[k] + 0.10f - 0.75f * d[k], z }); w.rotY (0.5f * std::sin ((float) f.time * 0.4f + (float) k * 1.7f)); w.rotZ (-0.9f * d[k] + 0.05f * std::sin ((float) f.time * 2.0f + (float) k)); w.set (serA, 0.5f); w.blob ({ 0, 0, 0 }, { 0.40f, 0.20f, 0.25f }, 20, 11); w.rod ({ -0.30f, 0.04f, 0 }, { -0.52f, 0.20f, 0 }, 0.13f, 0.02f); w.rod ({ 0.22f, 0.05f, 0 }, { 0.30f, 0.33f, 0 }, 0.12f, 0.09f); w.ball ({ 0.32f, 0.38f, 0 }, 0.155f); w.set (scr::red, 0.6f); w.push(); w.move ({ 0.49f, 0.36f, 0 }); w.blob ({}, { 0.13f, 0.035f, 0.08f }, 12, 7); w.pop(); w.set (mix (serA, scr::background, 0.25f), 0.4f); for (float s : { -1.0f, 1.0f }) w.blob ({ -0.06f, 0.05f, 0.20f * s }, { 0.25f, 0.12f, 0.07f }, 14, 9); w.set (scr::background, 1.0f); for (float s : { -1.0f, 1.0f }) w.ball ({ 0.40f, 0.43f, 0.115f * s }, 0.032f); w.pop();
            if (d[k] > 0.15f) for (int q = 1; q < 4; ++q) { std::vector<V> c; const float r = 0.25f * (float) q + 0.2f * std::fmod ((float) f.time, 1.0f); for (int i = 0; i < 24; ++i) { const float an = tau * (float) i / 24.0f; c.push_back ({ x + r * std::sin (an), surface (x, z) + 0.03f, z + r * std::cos (an) }); } w.wire (c, 1.4f, scr::text.withAlpha (0.6f * d[k] / (float) q), true); }
        }
        w.set (mix (scr::green, scr::panel, 0.15f).withAlpha (0.62f), 1.0f); w.mesh (90, 14, [&] (int i, int j) { const float x = w.ax * 1.02f * ((float) i / 44.5f - 1.0f), z = -1.5f + 2.6f * (float) j / 13.0f; return V { x, surface (x, z), z }; }); w.end (g);
    }
};
} // namespace xazaui
