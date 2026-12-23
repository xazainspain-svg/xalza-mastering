// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Coil springs under load, drawn to scale: 12 dB of gain reduction close the spring completely.
#pragma once
#include "Xaza3D.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 150, "ONE SPRING PER BAND: THE WEIGHT IS THE LEVEL, THE SHORTENING IS THE REDUCTION" };

struct Scene
{
    World w;
    float gr[4] {}, lv[4] {};
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        const int n = juce::jlimit (2, 4, (int) p.readParams().numBands); w.begin (a, f, { .pitch = 0.26f, .yaw = 0.0f, .sway = 0.09f, .lift = -0.06f, .size = 0.88f }); w.base (-1.0f, 0.45f); auto X = [&] (int k) { return w.ax * (2.0f * ((float) k + 0.5f) / (float) n - 1.0f) * 0.97f; }; const float floor = -0.92f, H = 1.18f; float hh[4] {};
        for (int k = 0; k < n; ++k)
        {
            gr[k] = ease (gr[k], -p.meters().grDb[(size_t) k].load(), f.dt, 0.05f); lv[k] = ease (lv[k], ramp (p.meters().levelDb[(size_t) k].load(), -54.0f, -6.0f), f.dt, 0.06f); const float x = X (k), h = hh[k] = H * (1.0f - 0.78f * ramp (gr[k], 0.0f, 12.0f)), r = 0.42f; const auto col = hue (k + 1);
            std::vector<V> s; for (int i = 0; i <= 7 * 18; ++i) { const float u = (float) i / (7.0f * 18.0f), an = u * tau * 7.0f; s.push_back ({ x + r * std::sin (an), floor + 0.04f + (h - 0.06f) * u, r * std::cos (an) }); } w.set (col, 1.0f); w.tube (s, 0.048f, 8); w.set (mix (scr::panelEdge, scr::text, 0.3f), 0.7f); w.rod ({ x, floor - 0.06f, 0 }, { x, floor, 0 }, 0.62f); w.rod ({ x, floor + h, 0 }, { x, floor + h + 0.05f, 0 }, 0.52f); w.rod ({ x, floor, 0 }, { x, floor + h, 0 }, 0.06f);
            const float m = 0.16f + 0.42f * lv[k], q = 0.34f + 0.16f * lv[k]; w.set (mix (scr::panelEdge, scr::text, 0.35f + 0.5f * lv[k]), 0.9f); w.rod ({ x, floor + h + 0.05f, 0 }, { x, floor + h + 0.05f + m, 0 }, q, q * 0.78f); w.ball ({ x, floor + h + 0.10f + m, 0 }, 0.08f);
            w.set (scr::text, 0.4f); w.rod ({ x + 0.80f, floor, 0 }, { x + 0.80f, floor + H + 0.05f, 0 }, 0.02f); for (int t = 0; t <= 4; ++t) w.hair ({ x + 0.72f, floor + H * (1.0f - 0.195f * (float) t), 0 }, { x + 0.88f, floor + H * (1.0f - 0.195f * (float) t), 0 }, 1.6f, scr::text); w.set (scr::red, 0.7f, 0.3f); w.ball ({ x + 0.80f, floor + h, 0 }, 0.075f);
        }
        w.end (g); for (int k = 0; k < n; ++k) w.label (g, { X (k) + 0.85f, floor + hh[k], 0 }, juce::String (-gr[k], 1) + " dB", 11.5f, scr::text, 34.0f);
    }
};
} // namespace xazaui
