// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Four courses from low to high. Bricks light up with the level of their region and are pushed out of the wall by the band limiter.
#pragma once
#include "Xaza3D.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 150, "THE WALL: EACH COURSE IS A BAND; LOOSE BRICKS ARE REDUCTION" };

struct Scene
{
    World w;
    float gr[4] {}, fin = 0.0f;
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        fin = ease (fin, -p.meters().finalGrDb.load(), f.dt, 0.05f); const float lim[] = { 25, 160, 1000, 6000, 20000 }; const int n = juce::jmin (4, (int) p.meters().bandGrDb.size()), cols = 16; w.begin (a, f, { .pitch = 0.38f, .yaw = 0.0f, .sway = 0.08f, .lift = -0.08f, .size = 0.90f }); w.base (-0.88f, 0.3f); const float bw = (1.80f * w.ax) / (float) cols, bh = 0.36f, x0 = -w.ax * 0.95f;
        for (int k = 0; k < n; ++k)
        {
            gr[k] = ease (gr[k], -p.meters().bandGrDb[(size_t) k].load(), f.dt, 0.05f); const float y = -0.88f + bh * ((float) k + 0.5f), out = ramp (gr[k], 0.0f, 8.0f);
            for (int c = 0; c < cols; ++c) { const float b = ((float) c + 1.0f) / (float) cols, v = Frame::mean (f.out, lim[k] * std::pow (lim[k + 1] / lim[k], b * 0.9f), lim[k] * std::pow (lim[k + 1] / lim[k], b * 0.9f + 0.1f)), kick = std::sin ((float) (c * 13 + k * 7)); w.push(); w.move ({ x0 + bw * ((float) c + (k % 2 ? 0.75f : 0.25f) + 0.25f), y, 0.75f * out * std::abs (kick) }); w.rotY (0.55f * out * kick); w.rotZ (0.12f * out * kick); w.set (mix (mix (scr::background, scr::green, 0.30f), hue (k), unit (v * 1.2f)), 0.35f, 0.12f * v); w.box ({}, { bw * 0.475f, bh * 0.46f, 0.26f }, 0.035f); w.pop(); }
        }
        w.set (scr::red, 0.5f, 0.2f + 0.8f * ramp (fin, 0.0f, 6.0f)); w.rod ({ x0, 0.66f, 0 }, { x0 + bw * ((float) cols + 0.5f), 0.66f, 0 }, 0.035f); w.end (g); for (int k = 0; k < n; ++k) w.label (g, { x0 + bw * ((float) cols + 0.6f), -0.88f + bh * ((float) k + 0.5f), 0 }, juce::String (-gr[k], 1), 12.0f, gr[k] > 0.3f ? scr::red : scr::text, 16.0f);
    }
};
} // namespace xazaui
