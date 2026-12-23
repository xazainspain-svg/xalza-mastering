// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Range built from the last eight seconds. Behind, the input in fog; in front, the output, with snow where the limiter holds it.
#pragma once
#include "Xaza3D.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 160, "PEAKS AS SUMMITS: THE CEILING IS THE GLASS NO MOUNTAIN CROSSES" };

struct Scene
{
    World w;
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        const float lim = value (p, "ceiling"), gain = value (p, "input"); w.begin (a, f, { .pitch = 0.34f, .yaw = 0.0f, .sway = 0.08f }); w.fog = 0.20f; const float X = w.ax * 0.98f; auto y = [&] (float db) { return juce::jmap (juce::jlimit (-42.0f, 10.0f, db), -42.0f, 0.0f, -0.95f, 0.42f); }; w.set (serA, 0.3f, 0.9f); w.ball ({ X * 0.80f, 0.42f, -2.6f }, 0.26f); w.flare ({ X * 0.80f, 0.42f, -2.6f }, 0.8f, serA.withAlpha (0.4f));
        const int n = 60, m = 11; auto range = [&] (bool out, float z0) { std::array<float, 60> pk; for (int i = 0; i < n; ++i) { float v = -90.0f; for (int k = 0; k < 4; ++k) { const auto& s = f.past[(size_t) (i * 4 + k)]; v = juce::jmax (v, out ? s.out : s.in + gain); } pk[(size_t) i] = v; }
            w.mesh (2 * n - 1, m, [&] (int i, int j) { const int k = i / 2; const float top = i % 2 ? juce::jmin (pk[(size_t) k], pk[(size_t) (k + 1)]) - 5.0f - 4.0f * (float) ((k * 7) % 3) : pk[(size_t) k], u = std::abs ((float) (j - m / 2)) / (float) (m / 2), rough = 0.10f * std::sin ((float) (i * 5 + j * 9)) * u; return V { X * ((float) i / (float) (n - 1) - 1.0f) + 0.04f * std::sin ((float) (i * 3 + j * 7)), -0.95f + (y (top) + 0.95f) * std::pow (1.0f - u, 1.25f) + rough * (1.0f - u), z0 + 0.13f * (float) (j - m / 2) }; },
            [&] (int i, int j) { const float u = std::abs ((float) (j - m / 2)) / (float) (m / 2); if (! out) return mix (scr::panel, scr::text, 0.32f); const float db = pk[(size_t) (i / 2)] - 14.0f * u - (i % 2 ? 6.0f : 0.0f); return mix (mix (scr::green, scr::background, 0.35f + 0.3f * u), juce::Colours::white, ramp (db, lim - 11.0f, lim - 5.0f)); }); };
        w.set (scr::green, 0.15f); range (false, -1.55f); range (true, -0.15f); const float c = y (lim) + 0.03f; w.set (scr::red.withAlpha (0.16f), 0.8f); w.quad ({ -X, c, -0.9f }, { X, c, -0.9f }, { X, c, 0.6f }, { -X, c, 0.6f }); const std::vector<V> e { { -X, c, -0.9f }, { X, c, -0.9f }, { X, c, 0.6f }, { -X, c, 0.6f } }; w.wire (e, 1.6f, scr::red, true);
        const V flag { X * 0.985f, y (f.ago (0.0f).out), -0.15f }; w.set (scr::text, 0.6f); w.rod (flag, flag + V { 0, 0.36f, 0 }, 0.018f); w.set (scr::red, 0.5f, 0.2f); w.tri (flag + V { 0, 0.36f, 0 }, flag + V { -0.26f, 0.28f, 0.04f * std::sin ((float) f.time * 8.0f) }, flag + V { 0, 0.20f, 0 }); w.end (g);
    }
};
} // namespace xazaui
