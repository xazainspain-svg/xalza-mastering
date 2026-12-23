// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Sixteen buckets share the delay time between them. The water in each one is the level the sound had when it entered.
#pragma once
#include "Xaza3D.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 130, "BUCKET BRIGADE: EVERY BUCKET HANDS ITS WATER TO THE NEXT" };

struct Scene
{
    World w;
    double beat = 0.0;
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        const auto s = p.settings(); const int n = 16; const float T = s.timeMsL * 0.001f; beat += f.dt * juce::jlimit (0.5, 6.0, (double) n / juce::jmax (0.05, (double) T) * 0.12); const float ph = (float) (beat - std::floor (beat)); const bool odd = ((int) beat) & 1; w.begin (a, f, { .pitch = 0.40f, .yaw = 0.0f, .sway = 0.07f, .size = 0.94f }); const float fl = -0.80f, dx = 1.90f * w.ax / (float) n, R1 = juce::jmin (0.31f, dx * 0.40f), R0 = R1 * 0.74f, H = 0.78f; w.base (fl, 0.4f);
        for (int k = 0; k < n; ++k)
        {
            const float t = T * ((float) k + 1.0f) / (float) n, v = juce::jmax (ramp (f.ago (t).in, -44.0f, -3.0f), s.feedback * ramp (f.ago (t + T).in, -44.0f, -3.0f)), x = dx * ((float) k - 7.5f), tip = ((k & 1) == (odd ? 1 : 0)) ? std::sin (ph * tau * 0.5f) : 0.0f; const auto col = mix (serB, scr::green, (float) k / (float) n); w.push(); w.move ({ x, fl + 0.02f + 0.42f * tip, 0 }); w.rotZ (-0.75f * tip);
            if (v > 0.02f) { const float h = (H - 0.10f) * v, r = R0 + (R1 - R0) * h / H - 0.02f; w.set (col, 1.0f, 0.18f); w.lathe ({}, { { 0.0f, 0.03f }, { R0 - 0.02f, 0.03f }, { r, 0.03f + h } }, 24); w.mesh (24, 2, [&] (int i, int j) { const float an = tau * (float) i / 24.0f, q = j ? r : 0.0f; return V { q * std::sin (an), 0.03f + h + 0.03f * std::sin (an + (float) f.time * 5.0f) * (j ? 1.0f : 0.0f), q * std::cos (an) }; }, nullptr, true, false); }
            const auto steel = mix (scr::panelEdge, scr::text, 0.45f); w.set (steel.withAlpha (0.30f), 1.0f); w.lathe ({}, { { R0, 0.0f }, { R1, H } }, 24); w.set (steel, 0.9f); w.torus ({ 0, H, 0 }, R1, 0.020f, 22, 5); w.torus ({ 0, 0.02f, 0 }, R0, 0.026f, 22, 5); w.torus ({ 0, H * 0.45f, 0 }, R0 + (R1 - R0) * 0.45f + 0.004f, 0.010f, 22, 4); std::vector<V> bow; for (int i = 0; i <= 11; ++i) { const float an = 3.14159f * (float) i / 11.0f; bow.push_back ({ R1 * std::cos (an), H + 0.30f * std::sin (an) * 0.8f, -0.20f * std::sin (an) }); } w.tube (bow, 0.012f, 5); w.pop();
            if (tip > 0.25f && v > 0.05f && k < n - 1) { std::vector<V> j; const V p0 { x + R1 * 1.5f, fl + 0.42f * tip + H * 0.80f, 0 }, p1 { x + dx, fl + 0.10f, 0 }; for (int i = 0; i <= 10; ++i) { const float u = (float) i / 10.0f; j.push_back ({ p0.x + (p1.x - p0.x) * u, p0.y + (p1.y - p0.y) * u * u, 0 }); } w.set (col, 1.0f, 0.2f); w.tube (j, 0.018f + 0.045f * v * tip, 7); }
        }
        w.end (g); words (g, juce::String (juce::roundToInt (s.timeMsL)) + " ms", Rect (a.getRight() - 104.0f, a.getY() + 1.0f, 100.0f, 14.0f), 13.0f, scr::text, juce::Justification::centredRight);
    }
};
} // namespace xazaui
