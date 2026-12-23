// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Standing waves with 1 .. 5 bellies on a wooden body. String 1 swings with the input, the others with the generated level of each harmonic.
#pragma once
#include "Xaza3D.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 150, "FIVE STRINGS: THE FUNDAMENTAL AND THE HARMONICS IT CREATES" };

struct Scene
{
    World w;
    double t = 0.0; float amp[5] {};
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        t += f.dt; const float gen = ramp (p.meters().genPeakDb.load(), -70.0f, -14.0f); const float lvl[] = { f.inLevel(), ramp (value (p, "h2"), -80.0f, -6.0f) * gen, ramp (value (p, "h3"), -80.0f, -6.0f) * gen, ramp (value (p, "h4"), -80.0f, -6.0f) * gen, ramp (value (p, "h5"), -80.0f, -6.0f) * gen };
        w.begin (a, f, { .pitch = 0.66f, .yaw = 0.0f, .sway = 0.05f, .size = 0.94f }); const float X = w.ax * 0.90f; w.set (mix (scr::panelEdge, scr::green, 0.16f), 0.5f); w.box ({ 0, -0.55f, 0 }, { w.ax * 0.97f, 0.10f, 1.10f }, 0.06f); w.ground (-0.44f, scr::panel.withAlpha (0.0f)); w.set (mix (scr::background, scr::green, 0.05f), 0.2f); w.blob ({ X * 0.25f, -0.455f, 0 }, { 0.75f, 0.02f, 0.75f }, 30, 5); w.set (scr::text, 0.8f); for (float s : { -1.0f, 1.0f }) w.box ({ s * X, -0.33f, 0 }, { 0.05f, 0.14f, 1.02f }, 0.03f);
        for (int k = 0; k < 5; ++k)
        {
            amp[k] = ease (amp[k], lvl[k], f.dt, 0.07f); const float z = -0.84f + 0.42f * (float) k; const auto col = hue (k); auto at = [&] (float u, float s) { const float e = 0.36f * amp[k] * s * std::sin (u * 3.14159f * (float) (k + 1)); return V { X * (2 * u - 1), -0.17f + e, z + 0.25f * e }; };
            for (int m = 1; m < 5; ++m) { std::vector<V> q; for (int i = 0; i <= 60; ++i) q.push_back (at ((float) i / 60.0f, std::cos ((float) (t * 9.0) + 0.6f * (float) m))); w.wire (q, 1.4f, col.withAlpha (0.42f - 0.07f * (float) m)); }
            std::vector<V> q; for (int i = 0; i <= 80; ++i) q.push_back (at ((float) i / 80.0f, std::cos ((float) (t * 9.0)))); w.set (col, 1.0f, 0.15f); w.tube (q, 0.034f - 0.004f * (float) k, 7); for (int n = 0; n <= k + 1; ++n) { w.set (mix (col, scr::text, 0.45f), 1.0f); w.ball ({ X * (2.0f * (float) n / (float) (k + 1) - 1.0f), -0.17f, z }, n == 0 || n == k + 1 ? 0.085f : 0.06f); }
        }
        w.end (g); for (int k = 0; k < 5; ++k) w.label (g, { -X, -0.17f, -0.84f + 0.42f * (float) k }, "H" + juce::String (k + 1), 11.0f, hue (k), -15.0f);
    }
};
} // namespace xazaui
