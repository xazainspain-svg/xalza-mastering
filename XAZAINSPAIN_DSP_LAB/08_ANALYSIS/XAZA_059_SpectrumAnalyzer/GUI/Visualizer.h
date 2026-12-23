// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Spectrogram of the output as a terrain that scrolls to the left: height and heat are level.
#pragma once
#include "Xaza3D.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 170, "HEAT RELIEF: LOW NOTES IN FRONT, HIGH NOTES BEHIND, NOW AT THE RIGHT" };

struct Scene
{
    World w;
    static constexpr int cols = 96, rows = 32; std::vector<std::array<float, rows>> land = std::vector<std::array<float, rows>> ((size_t) cols); float due = 0.0f;
    void draw (Graphics& g, Rect a, const Frame& f, auto&)
    {
        due += f.dt * 16.0f; for (int n = juce::jmin (6, (int) due); n > 0; --n) { std::rotate (land.begin(), land.begin() + 1, land.end()); for (int j = 0; j < rows; ++j) land.back()[(size_t) j] = f.live ? std::pow (Frame::at (f.out, 47.0f * (float) j / (float) (rows - 1)), 1.35f) : 0.0f; } due -= std::floor (due); for (int j = 0; j < rows; ++j) land.back()[(size_t) j] = f.live ? std::pow (Frame::at (f.out, 47.0f * (float) j / (float) (rows - 1)), 1.35f) : 0.0f;
        auto heat = [] (float v) { return v < 0.33f ? mix (mix (scr::background, scr::panel, 0.5f), serC, v * 3.0f) : v < 0.66f ? mix (serC, scr::red, (v - 0.33f) * 3.0f) : mix (scr::red, serA, unit ((v - 0.66f) * 3.0f)); }; w.begin (a, f, { .pitch = 0.72f, .yaw = 0.0f, .sway = 0.07f, .lift = 0.05f, .size = 0.96f }); w.base (-0.52f, 0.15f); const float X = w.ax * 0.92f, D = 1.15f; auto P = [&] (int i, int j) { return V { X * (2.0f * ((float) i - (i == cols - 1 ? 0.0f : due)) / (float) (cols - 1) - 1.0f), -0.45f + 0.95f * land[(size_t) i][(size_t) j], D - 2.0f * D * (float) j / (float) (rows - 1) }; };
        w.set (scr::text, 0.35f, 0.18f); w.mesh (cols, rows, P, [&] (int i, int j) { return heat (land[(size_t) i][(size_t) j]); }); w.mesh (cols, 2, [&] (int i, int j) { auto q = P (i, 0); return j ? q : V { q.x, -0.52f, q.z }; }, [&] (int i, int j) { return j ? heat (land[(size_t) i][0]) : scr::background; }); w.mesh (rows, 2, [&] (int i, int j) { auto q = P (cols - 1, i); return j ? q : V { q.x, -0.52f, q.z }; }, [&] (int i, int j) { return j ? heat (land[(size_t) (cols - 1)][(size_t) i]) : scr::background; }); std::vector<V> edge; for (int j = 0; j < rows; ++j) edge.push_back (P (cols - 1, j) + V { 0, 0.02f, 0 }); w.set (scr::text, 0.5f, 0.5f); w.tube (edge, 0.018f, 5); w.end (g);
        for (float hz1 : { 50.0f, 250.0f, 1000.0f, 5000.0f }) w.label (g, { X + 0.32f, -0.50f, D - 2.0f * D * Frame::bandAt (hz1) / 47.0f }, hz1 < 1000.0f ? juce::String ((int) hz1) : juce::String (juce::roundToInt (hz1 * 0.001f)) + "k", 11.0f, scr::text, 20.0f);
    }
};
} // namespace xazaui
