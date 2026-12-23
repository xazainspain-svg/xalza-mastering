// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Measures how much the dynamics shrink: upper jaw on the input, lower jaw on the output, 0 .. 24 dB with a fine scale.
#pragma once
#include "Xaza3D.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 150, "CALIPER: PEAK-TO-RMS DISTANCE OF THE *INPUT* AND OF THE *OUTPUT*" };

struct Scene
{
    World w;
    void draw (Graphics& g, Rect a, const Frame& f, auto&)
    {
        w.begin (a, f, { .pitch = 0.34f, .yaw = 0.0f, .sway = 0.05f }); w.base (-1.05f, 0.35f); const float x0 = -w.ax * 0.86f, u = w.ax * 1.70f / 24.0f; const auto steel = mix (scr::panel, scr::text, 0.55f); auto X = [&] (float db) { return x0 + u * juce::jlimit (0.0f, 24.0f, db); };
        w.set (steel, 0.9f); w.box ({ 0, 0, 0 }, { w.ax * 0.96f, 0.20f, 0.10f }, 0.03f); for (int i = 0; i <= 48; ++i) { const float x = X ((float) i * 0.5f); w.hair ({ x, 0.19f, 0.105f }, { x, i % 8 == 0 ? -0.02f : (i % 2 == 0 ? 0.06f : 0.12f), 0.105f }, i % 8 == 0 ? 2.0f : 1.0f, scr::background); }
        auto jaw = [&] (float x, float s, float out, Colour c, float z) { Path q; q.startNewSubPath (x, s * 0.12f); q.lineTo (x, s * 0.86f); q.lineTo (x + out * 0.16f, s * 0.62f); q.lineTo (x + out * 0.62f, s * 0.20f); q.lineTo (x + out * 0.62f, s * 0.12f); q.closeSubPath(); w.push(); w.move ({ 0, 0, z }); w.set (c, 0.9f); w.slab (q, 0.20f); w.pop(); };
        jaw (x0, 1.0f, -1.0f, steel, 0); jaw (x0, -1.0f, -1.0f, steel, 0); jaw (X (f.inCrest), 1.0f, 1.0f, serB, 0.03f); jaw (X (f.outCrest), -1.0f, 1.0f, scr::green, 0.03f);
        for (int k = 0; k < 2; ++k) { const float x = X (k ? f.outCrest : f.inCrest), y = k ? -0.14f : 0.14f; const auto c = k ? scr::green : serB; w.set (c, 0.9f); w.box ({ x + 0.30f, y, 0.13f }, { 0.34f, 0.07f, 0.05f }, 0.02f); w.set (mix (c, scr::text, 0.4f), 1.0f); w.rod ({ x + 0.35f, y * 1.9f, 0.13f }, { x + 0.35f, y * 1.9f, 0.27f }, 0.07f); const float ly = k ? -0.55f : 0.55f; w.set (c.withAlpha (0.38f), 0.6f); w.box ({ (x0 + x) * 0.5f, ly, 0 }, { juce::jmax (0.01f, (x - x0) * 0.5f), 0.13f, 0.06f }); }
        w.end (g); for (int i = 0; i <= 24; i += 4) w.label (g, { X ((float) i), -0.10f, 0.11f }, juce::String (i), 10.0f, scr::background); w.label (g, { (x0 + X (f.inCrest)) * 0.5f, 0.55f, 0.08f }, juce::String (f.inCrest, 1) + " dB", 12.0f, scr::text); w.label (g, { (x0 + X (f.outCrest)) * 0.5f, -0.55f, 0.08f }, juce::String (f.outCrest, 1) + " dB", 12.0f, scr::text);
    }
};
} // namespace xazaui
