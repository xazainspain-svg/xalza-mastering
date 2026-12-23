// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Chameleon: scales stand up with the level; body, presence and air change hue as the adaptive depth moves.
#pragma once
#include "Xaza3D.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 150, "SKIN OF SCALES: EACH COLUMN IS A BAND, THE COLOUR TURNS WITH THE CORRECTION" };

struct Scene
{
    World w;
    float depth = 0.0f;
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        depth = ease (depth, unit (p.engine.depth.load()), f.dt, 0.08f); w.begin (a, f, { .pitch = 0.72f, .yaw = 0.0f, .sway = 0.05f }); const float r = 0.27f, dx = r * 1.7f, dz = r * 0.95f; const int nx = (int) (2.1f * w.ax / dx) + 1, nz = 12;
        auto body = [&] (float x, float z) { const float u = unit (0.5f + 0.5f * x / w.ax); return 0.30f * std::cos (z * 0.95f) - 0.55f + 0.42f * Frame::at (f.out, 47.0f * u) * std::exp (-1.2f * z * z); };
        for (int k = 0; k < nz; ++k) for (int i = 0; i < nx; ++i)
        {
            const float x = -w.ax * 1.03f + dx * ((float) i + (k % 2 ? 0.5f : 0.0f)), z = -1.25f + dz * (float) k, b = 47.0f * unit (0.5f + 0.5f * x / w.ax), v = Frame::at (f.out, b), t = juce::jlimit (-1.0f, 1.0f, Frame::at (f.gain, b) / 8.0f), rise = unit (v * 1.4f * std::exp (-0.5f * z * z) + 0.10f * std::sin (x * 1.9f + (float) f.time * 1.3f + z));
            const auto col = mix (mix (scr::green, serA, unit (0.5f + 0.5f * std::sin (b * 0.13f + 4.0f * depth))), t > 0 ? serB : serC, std::abs (t)); w.set (mix (scr::panel, col, 0.22f + 0.78f * rise), 0.8f);
            const float y = body (x, z), y1 = body (x, z + r * 1.25f) + 0.05f + 0.22f * rise; const V top { x, y1 + 0.03f, z + r * 0.62f }, back { x, y, z - 0.02f }, tip { x, y1, z + r * 1.25f }, lf { x - r * 0.95f, (y + y1) * 0.5f - 0.03f, z + r * 0.45f }, rt { x + r * 0.95f, (y + y1) * 0.5f - 0.03f, z + r * 0.45f }; w.tri (back, lf, top); w.tri (back, top, rt); w.tri (lf, tip, top); w.tri (tip, rt, top);
        }
        const V e { w.ax * 0.90f, 0.10f, 0.45f }; w.set (mix (scr::panel, scr::green, 0.5f), 0.5f); w.push(); w.move (e); w.rotX (halfPi - 0.5f); w.torus ({}, 0.42f, 0.09f, 30, 8); w.pop(); w.set (serA, 1.0f); w.ball (e, 0.40f); const V look = unitOf ({ f.balance * 1.5f + 0.3f * std::sin ((float) f.time * 0.7f), 0.55f, 1.0f }); w.set (scr::background.darker (0.5f), 1.0f); w.push(); w.move (e + look * 0.33f); w.blob ({}, { 0.05f + 0.12f * (1.0f - depth), 0.17f, 0.10f }, 16, 9); w.pop();
        w.end (g); words (g, "ADAPTED " + juce::String (juce::roundToInt (depth * 100)) + " %", Rect (130, 14).withCentre ({ a.getRight() - 70.0f, a.getY() + 9.0f }), 10.0f, scr::text);
    }
};
} // namespace xazaui
