// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// One gesture: the sun climbs over the hills with the output level and its rays are the output bands.
#pragma once
#include "Xaza3D.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 150, "SUNRISE: THE LOUDER THE MIX, THE HIGHER THE SUN; RAYS = SPECTRUM" };

struct Scene
{
    World w;
    float up = 0.0f;
    void draw (Graphics& g, Rect a, const Frame& f, auto&)
    {
        up = ease (up, f.level(), f.dt, 0.4f); w.begin (a, f, { .pitch = 0.20f, .yaw = 0.0f, .sway = 0.08f }); const V c { 0, -0.55f + 0.75f * up, -0.9f }; const float R = 0.52f; w.flare (c - V { 0, 0, 0.5f }, 3.2f, scr::green.withAlpha (0.10f + 0.35f * up));
        for (int ring_ = 0; ring_ < 2; ++ring_) for (int i = 0; i < 48; ++i) { const float an = tau * ((float) i + 0.5f * (float) ring_) / 48.0f - 3.14159f, v = f.out[(size_t) i], tilt = ring_ ? 0.45f : -0.2f; const V d = unitOf ({ std::sin (an), std::cos (an), tilt }); w.set (i % 2 ? scr::green : serA, 0.6f, 0.45f); w.rod (c + d * (R + 0.10f), c + d * (R + 0.16f + 1.7f * std::pow (v, 1.4f)), 0.042f, 0.004f); }
        w.set (scr::green, 0.7f, 0.35f); w.ball (c, R); w.set (scr::background, 1.0f); for (float s : { -1.0f, 1.0f }) w.blob (c + V { s * 0.17f, 0.12f, 0.47f }, { 0.055f, 0.085f, 0.04f }, 12, 8); std::vector<V> sm; for (int i = 0; i <= 14; ++i) { const float t = -1.0f + 2.0f * (float) i / 14.0f, x = 0.24f * t, y = -0.10f - (0.08f + 0.14f * up) * (1.0f - t * t); sm.push_back (c + V { x, y, std::sqrt (juce::jmax (0.0f, R * R - x * x - y * y)) + 0.015f }); } w.tube (sm, 0.028f, 7);
        for (int k = 0; k < 3; ++k) { const float z = -0.35f + 0.55f * (float) k; w.set (mix (mix (scr::background, serC, 0.65f), scr::text, 0.10f * (float) k), 0.15f); w.mesh (70, 7, [&] (int i, int j) { const float u = (float) i / 69.0f, e = (float) j / 6.0f, y = -0.70f - 0.09f * (float) k + 0.17f * std::sin (u * (13.0f + 4.0f * (float) k) + 1.8f * (float) k); return V { w.ax * 1.12f * (2 * u - 1), y - 0.75f * (e - 0.3f) * (e - 0.3f), z - 0.35f + 0.8f * e }; }); }
        w.set (scr::green, 0.3f); juce::Random rnd (50); for (int i = 0; i < 26; ++i) { const float x = w.ax * (2.0f * rnd.nextFloat() - 1.0f) * 0.96f, s = 0.09f + 0.07f * rnd.nextFloat(), u = 0.5f + 0.5f * x / (w.ax * 1.12f), y = -0.88f + 0.17f * std::sin (u * 21.0f + 3.6f); w.set (mix (scr::background, scr::green, 0.35f), 0.1f); w.rod ({ x, y, 0.70f }, { x, y + s * 3.0f, 0.70f }, s, 0.0f); } w.end (g);
    }
};
} // namespace xazaui
