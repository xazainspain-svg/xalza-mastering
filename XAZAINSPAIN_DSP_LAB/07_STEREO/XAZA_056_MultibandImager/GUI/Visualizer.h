// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// The input wave enters a glass prism as white light. Each refracted beam opens with the width set for its band and shines with its level.
#pragma once
#include "Xaza3D.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 180, "PRISM: ONE BEAM IN, FOUR BANDS OUT, EACH AS WIDE AS IT SOUNDS" };

struct Scene
{
    World w;
    float wide[4] {}, v[4] {};
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        const float lim[] = { 25.0f, value (p, "f1"), value (p, "f2"), value (p, "f3"), 20000.0f }; w.begin (a, f, { .pitch = 0.50f, .yaw = 0.0f, .sway = 0.12f }); w.ground (-0.62f, mix (scr::panel, scr::text, 0.10f), 0.35f); const float X = w.ax * 0.98f, px = -w.ax * 0.36f; const V in { px - 0.36f, -0.02f, 0 }, out { px + 0.36f, 0.0f, 0 };
        std::vector<V> ray; for (int i = 0; i < 120; ++i) { const float u = (float) i / 119.0f, q = juce::jlimit (-1.0f, 1.0f, f.inL[(size_t) (i * 4)] * 2.0f) * (1.0f - u * u); ray.push_back ({ -X + (in.x + X) * u, -0.25f + 0.23f * u + 0.30f * q, 0.35f * (1.0f - u) }); } w.set (juce::Colours::white, 0.3f, 0.8f); w.tube (ray, 0.034f, 6); w.flare (in, 0.5f, juce::Colours::white.withAlpha (0.35f));
        for (int k = 0; k < 4; ++k) { const float width = p.state.getParameter ("w" + juce::String (k + 1)) != nullptr ? value (p, "w" + juce::String (k + 1)) : 1.0f, unitW = width > 4.0f ? width * 0.01f : width; wide[k] = ease (wide[k], unitW, f.dt, 0.15f); v[k] = ease (v[k], Frame::mean (f.out, lim[k], lim[k + 1]), f.dt, 0.08f); const float z = -0.95f + 0.62f * (float) k, open = 0.05f + 0.16f * juce::jmin (2.0f, wide[k]), y = 0.10f - 0.12f * (float) k; const auto col = hue (k); w.set (col, 0.4f, 0.30f + 0.6f * v[k]); w.mesh (24, 9, [&] (int i, int j) { const float u = (float) i / 23.0f, e = (float) j / 4.0f - 1.0f, x = out.x - 0.2f + (X - out.x + 0.2f) * u; return V { x, y * u - 0.02f + (0.02f + 0.20f * v[k] * u) * (1.0f - e * e) + 0.03f * u * std::sin (x * 5.0f - (float) f.time * 6.0f), z * u + e * (0.03f + (open) * u) }; }, [&] (int i, int j) { const float e = std::abs ((float) j / 4.0f - 1.0f); return mix (col, scr::background, 0.55f * e * (1.0f - 0.5f * (float) i / 23.0f)); }); w.set (col.withAlpha (0.7f), 0.2f, 1.0f); w.rod (in, out + V { -0.2f, -0.02f, 0 }, 0.018f, 0.03f); }
        Path t; t.addTriangle (0, 0.88f, 0.86f, -0.60f, -0.86f, -0.60f); w.push(); w.move ({ px, 0, 0 }); w.set (juce::Colours::white.withAlpha (0.15f), 1.0f); w.slab (t, 0.9f); const V pt[] = { { 0, 0.88f, 0 }, { 0.86f, -0.60f, 0 }, { -0.86f, -0.60f, 0 } }; for (int i = 0; i < 3; ++i) { const V q = pt[i], n = pt[(i + 1) % 3], d { 0, 0, 0.45f }; w.hair (q + d, n + d, 2.2f, scr::text); w.hair (q - d, n - d, 1.2f, scr::text.withAlpha (0.6f)); w.hair (q - d, q + d, 1.6f, scr::text.withAlpha (0.8f)); } w.pop();
        w.end (g); for (int k = 0; k < 4; ++k) w.label (g, { X * 0.90f, 0.13f - 0.12f * (float) k, -0.86f + 0.56f * (float) k }, juce::String (juce::roundToInt (100.0f * wide[k])) + " %", 12.0f, scr::text, 0.0f, -13.0f);
    }
};
} // namespace xazaui
