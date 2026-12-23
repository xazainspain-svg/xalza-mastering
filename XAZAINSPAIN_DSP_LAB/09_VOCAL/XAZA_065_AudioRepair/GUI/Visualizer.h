// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Dust falls where the removed sound is, low notes left and high notes right; clicks and clipped peaks drop as chips and the broom never stops.
#pragma once
#include "Xaza3D.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 130, "SWEPT AWAY: THE PILE IS WHAT WAS TAKEN OUT OF THE RECORDING" };

struct Scene
{
    World w;
    struct Grain { V p; float v, s; bool chip; }; std::vector<Grain> dust; float pile[96] {}; int seen = -1; juce::Random rnd { 65 };
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        w.begin (a, f, { .pitch = 0.36f, .yaw = 0.0f, .sway = 0.07f }); const float fl = -0.88f, X = w.ax * 0.95f; w.ground (fl, mix (scr::panel, scr::text, 0.10f), 0.2f, 0.5f); auto col = [&] (float x) { return juce::jlimit (0, 95, (int) (48.0f * (x / X + 1.0f))); }; for (int i = 0; i < 48; ++i) if (f.live && rnd.nextFloat() < 0.9f * f.add[(size_t) i] * f.dt * 30.0f && dust.size() < 260) dust.push_back ({ { X * (2.0f * ((float) i + rnd.nextFloat()) / 48.0f - 1.0f), 0.62f, 0.7f * (rnd.nextFloat() - 0.5f) }, 0.3f * rnd.nextFloat(), 0.018f + 0.022f * rnd.nextFloat(), false }); const int n = p.clicksFixed() + p.clipsFixed(); if (seen >= 0) for (int k = 0; k < juce::jmin (6, n - seen); ++k) dust.push_back ({ { X * (2.0f * rnd.nextFloat() - 1.0f), 0.62f, 0.5f * (rnd.nextFloat() - 0.5f) }, 0.6f, 0.06f, true }); seen = n;
        for (auto& d : dust) { d.v += 3.2f * f.dt; d.p.y -= d.v * f.dt; const int c = col (d.p.x); if (d.p.y < fl + pile[c]) { d.p.y = -99.0f; pile[c] += d.chip ? 0.06f : 0.018f; } } std::erase_if (dust, [] (const Grain& d) { return d.p.y < -50.0f; }); for (int i = 1; i < 95; ++i) { const float m = (pile[i - 1] + pile[i + 1]) * 0.5f; if (pile[i] > m + 0.02f) { const float t = (pile[i] - m) * 0.3f; pile[i] -= t; pile[i - 1] += t * 0.5f; pile[i + 1] += t * 0.5f; } } for (auto& v : pile) v = juce::jmin (v * (1.0f - 0.10f * f.dt), 0.95f);
        const auto dirt = mix (scr::dim, serA, 0.35f); w.set (dirt, 0.05f); w.mesh (96, 13, [&] (int i, int j) { const float e = (float) j / 6.0f - 1.0f, h = pile[i]; return V { X * ((float) i / 47.5f - 1.0f), fl + 0.004f + h * std::pow (1.0f - e * e, 0.8f) * (1.0f + 0.16f * std::sin ((float) (i * 7 + j * 13))), e * (0.15f + 0.62f * h) }; }, [&] (int i, int j) { return mix (dirt, scr::background, 0.18f + 0.18f * std::sin ((float) (i * 11 + j * 5))); });
        for (const auto& d : dust) if (d.chip) { w.push(); w.move (d.p); w.rotZ (d.p.y * 7.0f); w.rotX (d.p.y * 5.0f); w.set (scr::red, 0.6f, 0.2f); w.box ({}, { d.s, d.s * 0.35f, d.s * 0.7f }); w.pop(); } else { w.set (mix (scr::dim, scr::text, 0.4f), 0.2f); w.ball (d.p, d.s); }
        { const float bx = X * 0.85f * std::sin ((float) f.time * 0.35f), lean = 0.35f * std::cos ((float) f.time * 0.35f) + 0.10f * std::sin ((float) f.time * 5.0f); w.push(); w.move ({ bx, fl + pile[col (bx)] * 0.6f, 0.15f }); w.rotZ (lean); w.rotX (-0.25f); w.set (mix (serA, scr::background, 0.15f), 0.2f); w.mesh (22, 2, [&] (int i, int j) { const float an = tau * (float) i / 22.0f, k = j ? 1.0f : 1.25f + 0.10f * (float) (i % 2); return V { 0.24f * k * std::sin (an), j ? 0.34f : 0.0f, 0.09f * k * std::cos (an) }; }, nullptr, true, false); w.set (scr::red, 0.6f); w.box ({ 0, 0.38f, 0 }, { 0.25f, 0.05f, 0.10f }, 0.03f); w.set (mix (scr::text, serA, 0.4f), 0.5f); w.rod ({ 0, 0.40f, 0 }, { 0, 1.25f, 0 }, 0.032f); w.pop(); }
        std::vector<V> q; for (int i = 0; i < 150; ++i) q.push_back ({ X * (2.0f * (float) i / 149.0f - 1.0f), 0.66f + 0.20f * juce::jlimit (-1.0f, 1.0f, 2.0f * f.outL[(size_t) (i * 3)]), -0.2f }); w.set (scr::green, 0.7f, 0.25f); w.tube (q, 0.022f, 6); w.end (g); words (g, juce::String (p.clicksFixed()) + " CLICKS  " + juce::String (p.clipsFixed()) + " PEAKS REPAIRED", Rect (a.getRight() - 300.0f, a.getY() + 1.0f, 296.0f, 13.0f), 12.0f, scr::text, juce::Justification::centredRight);
    }
};
} // namespace xazaui
