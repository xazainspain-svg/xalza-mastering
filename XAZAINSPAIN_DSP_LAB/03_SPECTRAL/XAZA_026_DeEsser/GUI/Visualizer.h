// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Body waves = energy between 4 and 12 kHz at the output, tongue = reduction of the moment, pattern of the skin = the last seconds of input.
#pragma once
#include "Xaza3D.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 150, "THE SNAKE HISSES WITH THE SIBILANCE AND LIES STILL WHEN IT IS TAMED" };

struct Scene
{
    World w;
    float phase = 0.0f, hiss = 0.0f, tongue = 0.0f;
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        hiss = ease (hiss, Frame::mean (f.out, 4000, 12000), f.dt, 0.08f); tongue = ease (tongue, ramp (-p.engine.reductionDb.load(), 0.3f, 8.0f), f.dt, 0.05f); phase += f.dt * (1.0f + 7.0f * hiss); w.begin (a, f, { .pitch = 0.58f, .yaw = 0.0f, .sway = 0.06f }); w.base (-0.55f, 0.25f); const float x0 = -w.ax * 0.93f, L = w.ax * 1.62f; const int n = 170;
        auto rad = [] (float u) { const float t = juce::jmin (1.0f, u * 2.6f); return (0.03f + 0.25f * std::sqrt (t)) * (1.0f - 0.35f * ramp (u, 0.80f, 1.0f)); }; auto at = [&] (float u) { const float r = rad (u); return V { x0 + L * u, -0.55f + r + 0.55f * ramp (u, 0.86f, 1.0f), (0.15f + 0.85f * hiss) * std::sin (u * 17.0f - phase) * (0.35f + 0.65f * std::sin (juce::jmin (1.0f, u * 1.1f) * 3.0f)) }; };
        std::vector<V> b; for (int i = 0; i < n; ++i) b.push_back (at ((float) i / (float) (n - 1))); w.set (scr::green, 0.8f); w.mesh (12, n, [&] (int i, int j) { const V q = b[(size_t) j], d = unitOf (b[(size_t) juce::jmin (n - 1, j + 1)] - b[(size_t) juce::jmax (0, j - 1)]), side = unitOf (cross (d, { 0, 1, 0 })), up = cross (side, d); const float an = tau * (float) i / 12.0f, r = rad ((float) j / (float) (n - 1)); return q + side * (r * std::sin (an)) + up * (r * std::cos (an)); }, [&] (int i, int j) { const float v = ramp (f.past[(size_t) (Frame::histN - n + j)].in, -45.0f, -5.0f); const int d = std::min (i, 12 - i), k = j % 12 < 6 ? j % 12 : 11 - j % 12; return d <= k / 2 ? mix (scr::green, scr::background, 0.35f + 0.55f * v) : (d >= 5 ? mix (scr::green, scr::text, 0.45f) : scr::green); }, true, false);
        const V h = at (1.0f) + V { 0.20f, 0.02f, 0 }; w.set (scr::green, 0.8f); w.blob (h, { 0.42f, 0.19f, 0.30f }, 24, 13); for (float s : { -1.0f, 1.0f }) { w.set (serA, 1.0f, 0.2f); w.ball (h + V { 0.13f, 0.13f, 0.17f * s }, 0.075f); w.set (scr::background, 1.0f); w.ball (h + V { 0.175f, 0.15f, 0.20f * s }, 0.042f); }
        const float t = 0.10f + 0.85f * tongue, fl = 0.10f * std::sin ((float) f.time * 30.0f) * tongue; const V m = h + V { 0.40f, -0.05f, 0 }, q = m + V { t, fl, 0 }; w.set (scr::red, 0.6f, 0.2f); w.rod (m, q, 0.025f); for (float s : { -1.0f, 1.0f }) w.rod (q, q + V { 0.17f, fl, 0.11f * s }, 0.022f, 0.008f); w.end (g);
    }
};
} // namespace xazaui
