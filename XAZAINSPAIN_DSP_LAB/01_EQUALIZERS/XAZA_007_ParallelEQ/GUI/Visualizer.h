// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Dry signal plus four bands in parallel; the thickness of a pipe is what it contributes, the beaded ones subtract.
#pragma once
#include "Xaza3D.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 160, "FIVE PIPES RUN SIDE BY SIDE AND MEET AT THE OUTPUT" };

struct Scene
{
    World w;
    float phase = 0.0f;
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        phase += f.dt * (0.5f + 2.0f * f.level()); w.begin (a, f, { .pitch = 0.34f, .yaw = 0.0f, .sway = 0.08f }); w.ground (-1.0f, mix (scr::panel, scr::text, 0.10f), 0.3f); float total = 0.0f;
        for (int k = 0; k < 5; ++k)
        {
            float part = 0.55f, lev = f.inLevel(); bool minus = false;
            if (k > 0)
            {
                const auto id = "b" + juce::String (k); const float gain = value (p, id + "On") > 0.5f ? value (p, id + "Gain") : 0.0f;
                part = juce::jmin (1.6f, std::abs (std::pow (10.0f, std::abs (gain) / 20.0f) - 1.0f)); minus = gain < 0.0f; lev = Frame::at (f.in, Frame::bandAt (value (p, id + "Freq")));
            }
            const float an = tau * (float) k / 5.0f, r = 0.035f + 0.17f * part * lev, ly = k == 0 ? 0.0f : 0.62f * std::cos (an + 0.6f), lz = k == 0 ? 0.0f : 0.95f * std::sin (an + 0.6f); total += minus ? -r : r; const auto col = hue (k);
            auto at = [&] (float u) { const float m = juce::jlimit (0.0f, 1.0f, std::min (u / 0.22f, (0.88f - u) / 0.24f)), e = m * m * (3 - 2 * m); return V { w.ax * 0.94f * (2 * u - 1), ly * e + 0.05f * lev * std::sin (u * 26.0f - phase * 5.0f + (float) k), lz * e }; };
            if (minus) { w.set (col, 0.7f, 0.1f); for (int i = 0; i < 46; ++i) w.ball (at (std::fmod (((float) i + phase * 2.0f) / 46.0f, 1.0f)), r * 0.9f); }
            else { std::vector<V> t; for (int i = 0; i < 56; ++i) t.push_back (at ((float) i / 55.0f)); w.set (col, 0.8f, 0.06f); w.tube (t, r, 12); if (f.live) for (int i = 0; i < 9; ++i) { const auto q = at (std::fmod ((float) i / 9.0f + phase * 0.12f, 1.0f)); w.set (mix (col, scr::text, 0.6f), 0.9f, 0.4f); w.push(); w.move (q); w.rotZ (halfPi); w.torus ({}, r + 0.02f, 0.03f, 18, 6); w.pop(); } }
        }
        const float o = juce::jlimit (0.10f, 0.75f, 0.08f + total * 1.3f); w.set (mix (scr::panelEdge, scr::text, 0.55f), 0.9f); w.rod ({ w.ax * 0.91f, 0, 0 }, { w.ax * 0.97f, 0, 0 }, o, o); for (float x : { -0.965f, 0.90f }) { w.push(); w.move ({ w.ax * x, 0, 0 }); w.rotZ (halfPi); w.torus ({}, x < 0 ? 0.34f : o + 0.05f, 0.06f, 28, 8); w.pop(); } w.end (g);
    }
};
} // namespace xazaui
