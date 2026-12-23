// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Back waves: level before. Front waves: level after. The calmer the front, the more even the voice; the anchor chain is the gain reduction.
#pragma once
#include "Xaza3D.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 150, "THE BOAT RIDES THE LEVELLED SEA; THE SWELL BEHIND IS THE RAW VOICE" };

struct Scene
{
    World w;
    float yb = 0.0f, tilt = 0.0f, gr = 0.0f;
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        gr = ease (gr, std::abs (p.meters().gainReductionDb.load()), f.dt, 0.08f); w.begin (a, f, { .pitch = 0.36f, .yaw = 0.0f, .sway = 0.07f }); const float X = w.ax * 1.03f; std::array<float, 90> hi, ho; for (int i = 0; i < 90; ++i) { float u = 0.0f, v = 0.0f; for (int k = 0; k < 5; ++k) { const auto& q = f.ago (0.06f * (float) k + 5.0f * (1.0f - (float) i / 89.0f)); u += ramp (q.in, -48.0f, 0.0f); v += ramp (q.out, -48.0f, 0.0f); } hi[(size_t) i] = u / 5.0f; ho[(size_t) i] = v / 5.0f; }
        auto sea = [&] (float x, float z) { const float u = juce::jlimit (0.0f, 88.99f, 89.0f * 0.5f * (x / X + 1.0f)); const auto i = (size_t) u; const float fr = u - (float) i, h1 = hi[i] + (hi[i + 1] - hi[i]) * fr, h2 = ho[i] + (ho[i + 1] - ho[i]) * fr, k = ramp (z, -0.45f, -0.05f); return -0.85f + 0.95f * (h1 + (h2 - h1) * k) + 0.045f * std::sin (x * 3.4f + (float) f.time * 1.6f + z * 2.0f) + 0.030f * std::sin (x * 1.7f - (float) f.time * 1.1f - z * 5.0f); };
        w.set (serA, 0.3f, 0.9f); w.ball ({ X * 0.80f, 0.55f, -2.2f }, 0.24f); w.flare ({ X * 0.80f, 0.55f, -2.2f }, 0.9f, serA.withAlpha (0.4f)); const auto front = mix (scr::background, scr::green, 0.62f), back = mix (scr::background, serB, 0.45f); w.set (front, 1.0f); w.mesh (90, 22, [&] (int i, int j) { const float x = X * ((float) i / 44.5f - 1.0f), z = 1.25f - 2.9f * (float) j / 21.0f; return V { x, sea (x, z), z }; }, [&] (int i, int j) { const float z = 1.25f - 2.9f * (float) j / 21.0f; const auto c = mix (back, front, ramp (z, -0.5f, -0.1f)); const float h = z < -0.25f ? hi[(size_t) i] : ho[(size_t) i]; return mix (c, scr::text, 0.45f * ramp (h, 0.55f, 1.0f)); });
        const float bx = w.ax * 0.25f, y1 = sea (bx, 0.35f), sl = std::atan ((sea (bx + 0.35f, 0.35f) - sea (bx - 0.35f, 0.35f)) / 0.70f); yb = yb == 0.0f ? y1 : ease (yb, y1, f.dt, 0.08f); tilt = ease (tilt, juce::jlimit (-0.5f, 0.5f, sl), f.dt, 0.12f); w.push(); w.move ({ bx, yb + 0.03f, 0.35f }); w.rotZ (tilt); w.rotX (0.07f * std::sin ((float) f.time * 1.3f)); w.set (scr::red, 0.7f);
        w.mesh (21, 9, [&] (int i, int j) { const float u = (float) i / 10.0f - 1.0f, e = (float) j / 4.0f - 1.0f, half = 0.19f * std::pow (juce::jmax (0.0f, 1.0f - std::abs (u) * std::abs (u) * (u > 0 ? 1.0f : 0.55f)), 0.6f), d = 0.20f * (1.0f - 0.5f * u * u); return V { 0.62f * u + (u > 0 ? 0.06f : 0.0f) * std::abs (e), 0.13f + 0.05f * u * u - d * (1.0f - e * e), half * e }; }, nullptr); w.set (mix (scr::text, serA, 0.35f), 0.4f); w.mesh (15, 2, [&] (int i, int j) { const float u = ((float) i / 7.0f - 1.0f) * 0.92f, half = 0.17f * std::pow (juce::jmax (0.0f, 1.0f - u * u * (u > 0 ? 1.0f : 0.55f)), 0.6f); return V { 0.62f * u, 0.12f + 0.05f * u * u, half * (j ? 1.0f : -1.0f) }; }, nullptr);
        w.set (scr::text, 0.5f); w.rod ({ 0, 0.1f, 0 }, { 0, 1.10f, 0 }, 0.018f); w.set (scr::text, 0.2f, 0.08f); auto sail = [&] (float x0, float x1, float h) { w.mesh (9, 9, [&] (int i, int j) { const float u = (float) i / 8.0f, v = (float) j / 8.0f, k = (1.0f - v); return V { x0 + (x1 - x0) * u * k, 0.22f + h * v, 0.13f * std::sin (3.14159f * u) * k * (1.0f + 0.3f * std::sin ((float) f.time * 2.0f)) }; }, nullptr); }; sail (0.04f, 0.56f, 0.84f); sail (-0.04f, -0.46f, 0.70f); w.pop();
        const V c0 { bx - 0.55f, yb + 0.12f, 0.58f }; const float len = 0.10f + 0.085f * juce::jmin (gr, 10.0f); w.set (mix (scr::text, scr::panelEdge, 0.3f), 0.9f); for (float q = 0.0f; q < len; q += 0.06f) w.ball (c0 - V { 0, q, -0.25f * q }, 0.024f); w.set (scr::red, 0.7f, 0.3f); w.ball (c0 - V { 0, len + 0.03f, -0.25f * len }, 0.06f); w.end (g);
    }
};
} // namespace xazaui
