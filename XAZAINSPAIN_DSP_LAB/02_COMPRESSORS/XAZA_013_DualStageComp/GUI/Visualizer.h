// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// The signal is a bar on a conveyor; each press comes down by its own gain reduction and leaves the bar thinner.
#pragma once
#include "Xaza3D.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 160, "TWO PRESSES IN SERIES: STAGE 1, THEN STAGE 2" };

struct Scene
{
    World w;
    float g1 = 0.0f, g2 = 0.0f, belt = 0.0f;
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        g1 = ease (g1, -p.meters().stage1GrDb.load(), f.dt, 0.05f); g2 = ease (g2, -p.meters().stage2GrDb.load(), f.dt, 0.03f); belt += f.dt * 2.0f; w.begin (a, f, { .pitch = 0.30f, .yaw = 0.0f, .sway = 0.08f, .lift = -0.08f, .size = 0.92f }); w.base (-1.0f, 0.25f);
        const float floor = -0.68f, X = w.ax * 0.95f, x1 = -w.ax * 0.36f, x2 = w.ax * 0.34f, pw = 0.95f, h0 = 0.10f + 0.85f * f.inLevel(), h1 = juce::jmax (0.07f, h0 - 0.06f * g1), h2 = juce::jmax (0.05f, h1 - 0.06f * g2);
        Path bar; bar.startNewSubPath (-X, floor); bar.lineTo (X, floor); bar.lineTo (X, floor + h2); bar.lineTo (x2 - pw * 0.8f, floor + h2); bar.lineTo (x2 - pw, floor + h1); bar.lineTo (x1 - pw * 0.8f, floor + h1); bar.lineTo (x1 - pw, floor + h0); bar.lineTo (-X, floor + h0); bar.closeSubPath(); w.set (scr::green, 0.8f, 0.05f); w.slab (bar, 0.95f);
        w.set (mix (scr::panelEdge, scr::background, 0.3f), 0.3f); w.box ({ 0, floor - 0.04f, 0 }, { X, 0.035f, 0.62f }, 0.02f); for (float x = -X + 0.15f; x < X; x += 0.5f) { const V r { x, floor - 0.19f, 0 }; w.set (mix (scr::panelEdge, scr::text, 0.35f), 0.8f); w.rod (r + V { 0, 0, -0.6f }, r + V { 0, 0, 0.6f }, 0.11f); const float an = belt * 3.0f; w.set (scr::text, 0.6f); w.ball (r + V { 0.07f * std::sin (an), 0.07f * std::cos (an), 0.61f }, 0.022f); }
        auto press = [&] (float x, float h, float gr) { const float head = floor + h; w.set (mix (scr::panelEdge, scr::text, 0.7f), 1.0f); w.rod ({ x, head + 0.18f, 0 }, { x, 1.0f, 0 }, 0.17f); w.set (gr > 0.3f ? mix (scr::text, scr::red, ramp (gr, 0.0f, 8.0f)) : scr::text, 0.6f); w.box ({ x, head + 0.10f, 0 }, { pw * 0.80f, 0.09f, 0.62f }, 0.03f); w.set (mix (scr::panelEdge, scr::text, 0.25f), 0.7f); for (float s : { -1.0f, 1.0f }) w.rod ({ x + s * pw, -0.95f, -0.62f }, { x + s * pw, 0.95f, -0.62f }, 0.07f); w.box ({ x, 0.93f, -0.3f }, { pw * 1.12f, 0.08f, 0.45f }, 0.03f); };
        press (x1, h1, g1); press (x2, h2, g2); w.end (g); w.label (g, { x1 + pw, 0.55f, 0 }, "STAGE 1  " + juce::String (-g1, 1) + " dB", 11.0f, scr::text, 66.0f); w.label (g, { x2 + pw, 0.55f, 0 }, "STAGE 2  " + juce::String (-g2, 1) + " dB", 11.0f, scr::text, 66.0f);
    }
};
} // namespace xazaui
