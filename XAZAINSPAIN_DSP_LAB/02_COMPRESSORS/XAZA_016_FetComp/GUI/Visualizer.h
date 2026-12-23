// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// High voltage between two electrodes: the number and the violence of the arcs follow the gain reduction of the instant.
#pragma once
#include "Xaza3D.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 130, "EVERY FAST REDUCTION JUMPS THE GAP" };

struct Scene
{
    World w;
    juce::Random rnd { 16 }; float gr = 0.0f; int age = 0; std::vector<std::vector<V>> arcs;
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        gr = juce::jmax (ramp (-p.meters().gainReductionDb.load(), 0.0f, 14.0f), gr - 2.2f * f.dt); w.begin (a, f, { .pitch = 0.30f, .yaw = 0.0f, .sway = 0.07f }); w.base (-0.92f, 0.6f); const float X = w.ax * 0.84f;
        if (++age % 2 == 0) { arcs.clear(); const int n = f.live ? juce::roundToInt (gr * 7.0f + (gr > 0.02f ? 0.6f : 0.0f)) : 0; for (int k = 0; k < n; ++k) { const float amp = 0.12f + 0.9f * gr * rnd.nextFloat(), an = tau * rnd.nextFloat(); std::vector<V> b { { -X, 0, 0 } }; for (int i = 1; i < 34; ++i) { const float u = (float) i / 34.0f, bow = std::sin (u * 3.14f) * amp; b.push_back ({ -X + 2 * X * u + (rnd.nextFloat() - 0.5f) * 0.25f, bow * std::cos (an) * 0.8f + (rnd.nextFloat() - 0.5f) * 0.6f * amp, bow * std::sin (an) + (rnd.nextFloat() - 0.5f) * 0.8f * amp }); if (rnd.nextFloat() < 0.12f * gr + 0.02f) arcs.push_back ({ b.back(), b.back() + V { (rnd.nextFloat() - 0.3f) * 0.7f, (rnd.nextFloat() - 0.5f) * 0.9f, (rnd.nextFloat() - 0.5f) * 1.2f } }); } b.push_back ({ X, 0, 0 }); arcs.push_back (b); } }
        for (const auto& b : arcs) { w.wire (b, 8.0f, scr::green.withAlpha (0.16f)); w.wire (b, 2.2f, mix (scr::green, juce::Colours::white, 0.65f)); }
        for (float s : { -1.0f, 1.0f }) { w.flare ({ s * X, 0, 0 }, 0.5f + 1.3f * gr, scr::green.withAlpha (0.18f + 0.6f * gr)); w.set (scr::text, 1.0f, 0.4f * gr); w.ball ({ s * X, 0, 0 }, 0.17f); w.set (mix (scr::panelEdge, scr::text, 0.6f), 1.0f); w.rod ({ s * X, 0, 0 }, { s * (X + 0.5f), 0, 0 }, 0.07f, 0.12f); w.push(); w.move ({ s * (X + 0.55f), 0, 0 }); w.rotZ (halfPi); w.set (mix (scr::panelEdge, scr::text, 0.3f), 0.7f); for (int k = 0; k < 3; ++k) w.torus ({ 0, -s * 0.17f * (float) k, 0 }, 0.24f, 0.10f, 26, 8); w.pop(); w.rod ({ s * (X + 0.72f), -0.92f, 0 }, { s * (X + 0.72f), 0, 0 }, 0.14f, 0.09f); }
        w.end (g);
    }
};
} // namespace xazaui
