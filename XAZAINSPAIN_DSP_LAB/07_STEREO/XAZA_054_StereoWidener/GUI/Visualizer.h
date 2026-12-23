// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Every direction of the stereo field is a ray of the sun; its length is the energy that comes from there. The sea mirrors the sky.
#pragma once
#include "Xaza3D.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 180, "SUNSET PANORAMA: THE WIDER THE MIX, THE WIDER THE SKY" };

struct Scene
{
    World w;
    float e[61] {};
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        float now[61] {}, top = 1.0e-4f; for (int i = 0; i < Frame::waveN; ++i) { const float m = f.outL[(size_t) i] + f.outR[(size_t) i], s = f.outR[(size_t) i] - f.outL[(size_t) i], n = std::sqrt (m * m + s * s); if (n < 0.002f) continue; const float an = std::atan2 (s, std::abs (m) + 1.0e-6f) * (m < 0 ? -1.0f : 1.0f); now[juce::jlimit (0, 60, juce::roundToInt (30.0f + 30.0f * an / halfPi))] += n * n; } for (auto& v : now) top = juce::jmax (top, v);
        g.setGradientFill (juce::ColourGradient (mix (scr::background, serC, 0.20f), 0, a.getY(), mix (scr::background, serA, 0.45f), 0, a.getY() + a.getHeight() * 0.7f, false)); g.fillRect (a.expanded (6.0f)); w.begin (a, f, { .pitch = 0.16f, .yaw = 0.0f, .sway = 0.05f }); const float hor = -0.45f; const V c { 0, hor, -0.8f }; w.ground (hor, mix (scr::background, scr::green, 0.30f), 0.6f); w.flare (c, 2.6f, serA.withAlpha (0.25f + 0.35f * f.level()));
        for (int i = 0; i < 61; ++i) { e[i] = ease (e[i], std::sqrt (now[i] / top) * (0.4f + 0.6f * f.level()), f.dt, 0.14f); const float an = halfPi * 0.97f * ((float) i - 30.0f) / 30.0f, sx = 1.0f + 2.4f * std::abs (std::sin (an)); const V d { std::sin (an) * sx, std::cos (an), 0 }; w.set (mix (serA, scr::green, std::abs ((float) i - 30.0f) / 30.0f), 0.6f, 0.25f + 0.5f * e[i]); w.rod (c + V { std::sin (an), std::cos (an), 0 } * 0.42f, c + d * (0.50f + 1.25f * e[i]), 0.034f, 0.008f); }
        w.set (serA, 0.4f, 0.75f); w.ball (c, 0.36f); w.set (mix (scr::background, scr::green, 0.35f), 1.0f); for (int k = 0; k < 9; ++k) { const float z = -0.5f + 0.17f * (float) k, half = (0.5f + 0.13f * (float) k) * (0.6f + 0.8f * f.level()); std::vector<V> q; for (int i = 0; i <= 12; ++i) q.push_back ({ half * ((float) i / 6.0f - 1.0f) + 0.05f * std::sin ((float) f.time * 2.0f + (float) k), hor + 0.02f + 0.012f * std::sin ((float) f.time * 4.0f + (float) (i + k * 2)), z }); w.set (serA, 0.5f, 0.6f); w.tube (q, 0.014f, 5); }
        for (int k = 0; k < 3; ++k) { const float x = w.ax * (k == 0 ? -0.62f : k == 1 ? 0.55f : 0.80f), s = 0.14f + 0.04f * (float) k; w.push(); w.move ({ x, hor + 0.02f + 0.012f * std::sin ((float) f.time * 1.6f + (float) k), 0.1f - 0.4f * (float) k }); w.rotZ (0.06f * std::sin ((float) f.time * 1.3f + (float) k)); w.set (mix (scr::background, scr::red, 0.4f), 0.5f); w.blob ({ 0, 0.02f, 0 }, { s * 1.4f, s * 0.35f, s * 0.5f }, 14, 7); w.set (scr::text, 0.2f); w.tri ({ 0.03f, s * 0.4f, 0 }, { s * 1.2f, s * 0.4f, 0.03f }, { 0.03f, s * 3.0f, 0 }); w.tri ({ -0.03f, s * 0.4f, 0 }, { -s * 0.8f, s * 0.4f, 0.03f }, { -0.03f, s * 2.5f, 0 }); w.pop(); } w.end (g);
        const float in = p.engine.inCorrelation.load(), out = p.engine.outCorrelation.load(); words (g, "CORRELATION " + juce::String (in, 2) + " > " + juce::String (out, 2), Rect (a.getRight() - 230.0f, a.getBottom() - 18.0f, 226.0f, 14.0f), 12.0f, out < 0 ? scr::red : scr::text, juce::Justification::centredRight);
    }
};
} // namespace xazaui
