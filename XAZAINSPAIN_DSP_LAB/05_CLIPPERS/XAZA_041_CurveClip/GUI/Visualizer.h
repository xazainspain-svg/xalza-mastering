// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Wire flowers bent by the output wave; the more the peaks are rounded off, the closer the flower gets to a plain ring.
#pragma once
#include "Xaza3D.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 170, "DRAWN WITH CURVE TEMPLATES: ONE FLOWER EVERY HALF SECOND" };

struct Scene
{
    World w;
    struct Flower { std::vector<V> p; }; std::vector<Flower> done; float age = 0.0f, slide = 0.0f;
    void draw (Graphics& g, Rect a, const Frame& f, auto&)
    {
        w.begin (a, f, { .pitch = 0.40f, .yaw = 0.0f, .sway = 0.06f }); w.base (-0.98f, 0.45f); const float step = 2.15f; const int n = (int) (2.0f * w.ax / step) + 1; age += f.dt; slide = ease (slide, 0.0f, f.dt, 0.08f); float top = 0.02f; for (float v : f.outL) top = juce::jmax (top, std::abs (v)); const float lev = 0.35f + 0.65f * f.level(), sharp = ramp (f.outCrest, 2.0f, 16.0f);
        Flower now; for (int i = 0; i < 260; ++i) { const float t = tau * 5.0f * (float) i / 260.0f, q = f.outL[(size_t) (i * 2 % 500)] / top, r = lev * (0.66f + 0.20f * std::cos (t * 1.4f) + 0.16f * sharp * q); now.p.push_back ({ r * std::sin (t) + 0.16f * lev * std::sin (t * 2.4f), 0.42f * lev * std::sin (t * 1.4f), r * std::cos (t) - 0.16f * lev * std::cos (t * 2.4f) }); }
        if (age > 0.5f && f.live) { age = 0.0f; slide = 1.0f; done.push_back (now); if ((int) done.size() > n) done.erase (done.begin()); }
        for (int k = 0; k <= (int) done.size(); ++k) { const int back = (int) done.size() - k; const bool last = back == 0; w.push(); w.move ({ w.ax * 0.97f - step * (0.5f + (float) back - (last ? 0.0f : slide)), 0.0f, 0 }); w.rotX (0.55f); w.rotY ((float) f.time * (last ? 0.8f : 0.3f)); w.set (hue (k + 1), 1.0f, last ? 0.12f : 0.0f); w.tube (last ? now.p : done[(size_t) k].p, last ? 0.038f : 0.026f, 6, true); if (last) { w.set (mix (scr::panelEdge, scr::text, 0.5f), 0.8f); w.torus ({}, 1.02f, 0.018f, 48, 6); } w.pop(); }
        w.end (g);
    }
};
} // namespace xazaui
