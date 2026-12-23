// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Yin-yang in relief: the border between the halves moves with the mid and side level of the output; each half rises with its own level and the disc turns with the balance.
#pragma once
#include "Xaza3D.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Right, 230, "MID AND SIDE IN BALANCE: THE LARGER HALF HAS MORE LEVEL" };

struct Scene
{
    World w;
    float m = 0.0f, s = 0.0f, turn = 0.0f;
    void draw (Graphics& g, Rect a, const Frame& f, auto&)
    {
        m = ease (m, ramp (dbOf (f.mid), -48.0f, 0.0f), f.dt, 0.1f); s = ease (s, ramp (dbOf (f.side), -48.0f, 0.0f), f.dt, 0.1f); turn = ease (turn, juce::jlimit (-0.9f, 0.9f, 2.0f * f.balance), f.dt, 0.3f); const float R = 0.74f, t = m + s > 0.01f ? m / (m + s) : 0.5f, r1 = R * juce::jlimit (0.18f, 0.82f, t), r2 = R - r1; const auto M = scr::green, S = serB; w.begin (a, f, { .pitch = 0.42f, .yaw = 0.0f, .sway = 0.42f }); w.base (-juce::jmin (1.35f, w.ay * 0.80f), 0.35f);
        w.push(); w.rotZ (-0.35f - turn); w.set (mix (scr::panelEdge, scr::text, 0.4f), 0.9f); w.push(); w.rotX (halfPi); w.torus ({}, R + 0.05f, 0.05f, 56, 10); w.set (mix (scr::background, scr::panelEdge, 0.6f), 0.3f); w.rod ({ 0, -0.06f, 0 }, { 0, -0.02f, 0 }, R + 0.03f); w.pop();
        for (int k = 0; k < 2; ++k) { Path y; if (k == 0) { y.addCentredArc (0, 0, R, R, 0, 0.0f, tau * 0.5f, true); y.addCentredArc (0, R - r2, r2, r2, 0, tau * 0.5f, tau, false); y.addCentredArc (0, -R + r1, r1, r1, 0, tau * 0.5f, 0.0f, false); } else { y.addCentredArc (0, 0, R, R, 0, tau, tau * 0.5f, true); y.addCentredArc (0, R - r2, r2, r2, 0, tau * 0.5f, tau, false); y.addCentredArc (0, -R + r1, r1, r1, 0, tau * 0.5f, 0.0f, false); } y.closeSubPath(); const float d = 0.10f + 0.26f * (k == 0 ? m : s); w.push(); w.move ({ 0, 0, d * 0.5f }); w.set (k == 0 ? M : S, 0.7f); w.slab (y, d); w.pop(); }
        w.set (S, 1.0f, 0.1f); w.ball ({ 0, -R + r1, 0.10f + 0.26f * m }, r1 * (0.12f + 0.28f * s)); w.set (M, 1.0f, 0.1f); w.ball ({ 0, R - r2, 0.10f + 0.26f * s }, r2 * (0.12f + 0.28f * m)); w.pop();
        for (int i = 0; i < 48; ++i) { const float an = tau * (float) i / 48.0f, v = f.out[(size_t) i]; const V d { std::sin (an), std::cos (an), 0 }; w.set (mix (M, S, (float) i / 47.0f), 0.5f, 0.3f * v); w.rod (d * (R + 0.13f), d * (R + 0.15f) + V { 0, 0, 0.02f + 0.55f * v }, 0.022f); }
        w.end (g); words (g, "MID " + juce::String (juce::jmax (-99.0f, dbOf (f.mid)), 1), Rect (a.getX(), a.getBottom() - 36.0f, a.getWidth() * 0.5f, 18.0f), 14.0f, M); words (g, "SIDE " + juce::String (juce::jmax (-99.0f, dbOf (f.side)), 1), Rect (a.getCentreX(), a.getBottom() - 36.0f, a.getWidth() * 0.5f, 18.0f), 14.0f, S);
    }
};
} // namespace xazaui
