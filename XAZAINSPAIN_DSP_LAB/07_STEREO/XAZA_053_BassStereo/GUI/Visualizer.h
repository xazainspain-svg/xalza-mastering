// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Two woofers driven by the low end of each output channel; the hoops between them are the four bands of side content, with their correlation.
#pragma once
#include "Xaza3D.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 170, "TWO SUBWOOFERS: IF THE CONES MOVE TOGETHER, THE BASS IS MONO" };

struct Scene
{
    World w;
    float l = 0.0f, r = 0.0f, s4[4] {};
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        auto low = [&] (const auto& x) { float s = 0.0f; for (int i = 0; i < 160; ++i) s += x[(size_t) (Frame::waveN - 160 + i)]; return s / 160.0f; }; const float k = 2.4f; l = ease (l, juce::jlimit (-1.0f, 1.0f, k * low (f.outL)), f.dt, 0.025f); r = ease (r, juce::jlimit (-1.0f, 1.0f, k * low (f.outR)), f.dt, 0.025f); w.begin (a, f, { .pitch = 0.20f, .yaw = 0.0f, .sway = 0.12f, .lift = 0.06f, .size = 0.88f }); w.base (-0.98f, 0.4f);
        for (float s : { -1.0f, 1.0f })
        {
            const float m = 0.22f * (s < 0 ? l : r); const auto col = s < 0 ? serA : serB; w.push(); w.move ({ s * w.ax * 0.68f, 0, 0 }); w.rotY (-s * 0.62f); w.set (mix (scr::panel, scr::text, 0.16f), 0.3f); w.box ({ 0, 0, -0.62f }, { 1.02f, 0.97f, 0.56f }, 0.07f); w.rotX (halfPi); w.set (mix (scr::panelEdge, scr::text, 0.45f), 0.9f); w.lathe ({}, { { 0.90f, -0.08f }, { 0.90f, 0.05f }, { 0.78f, 0.05f } }, 44); w.set (mix (scr::background, scr::text, 0.12f), 0.7f); w.torus ({ 0, 0.04f + m * 0.5f, 0 }, 0.71f, 0.085f, 44, 10); w.set (col, 0.4f); w.lathe ({ 0, m, 0 }, { { 0.66f, 0.05f }, { 0.52f, -0.02f }, { 0.34f, -0.05f }, { 0.22f, -0.055f } }, 44); w.set (mix (col, scr::text, 0.4f), 1.0f); w.lathe ({ 0, m - 0.05f, 0 }, { { 0.25f, 0.0f }, { 0.21f, 0.09f }, { 0.12f, 0.15f }, { 0.0f, 0.17f } }, 30);
            w.set (scr::text, 0.9f); for (int q = 0; q < 6; ++q) { const float an = tau * (float) q / 6.0f; w.ball ({ 0.84f * std::sin (an), 0.05f, 0.84f * std::cos (an) }, 0.032f); } for (int q = 0; q < 4; ++q) { const float u = std::fmod ((float) f.time * 1.2f + 0.25f * (float) q, 1.0f); std::vector<V> c; for (int i = 0; i < 44; ++i) { const float an = tau * (float) i / 44.0f; c.push_back ({ (0.7f + 0.3f * u) * std::sin (an), 0.2f + 1.7f * u, (0.7f + 0.3f * u) * std::cos (an) }); } w.wire (c, 2.4f, col.withAlpha (juce::jlimit (0.0f, 1.0f, (0.12f + 3.0f * std::abs (m)) * (1.0f - u))), true); } w.pop();
        }
        for (int i = 0; i < 4; ++i) { s4[i] = ease (s4[i], ramp (p.engine.sideToMidDb[(size_t) i].load(), -40.0f, 0.0f), f.dt, 0.12f); const V c { w.ax * 0.115f * ((float) i * 2.0f - 3.0f), 0.05f, 0 }; w.set (mix (scr::panelEdge, scr::text, 0.4f), 0.8f); w.rod (c - V { 0, 1.03f, 0 }, c - V { 0, 0.55f, 0 }, 0.03f); w.push(); w.move (c); w.rotY (0.5f * std::sin ((float) f.time * 0.6f + (float) i)); w.scale ({ 0.16f + 0.84f * s4[i], 1, 1 }); w.rotX (halfPi); w.set (hue (i + 1), 0.9f, 0.15f + 0.3f * s4[i]); w.torus ({}, 0.50f, 0.055f, 40, 10); w.set (hue (i + 1).withAlpha (0.16f), 0.6f); w.plate ({}, { 0, 1, 0 }, 0.47f); w.pop(); }
        w.end (g); for (int i = 0; i < 4; ++i) { const float corr = p.engine.correlation[(size_t) i].load(); w.label (g, { w.ax * 0.115f * ((float) i * 2.0f - 3.0f), -0.74f, 0.2f }, juce::String (corr, 2), 12.0f, corr < 0.0f ? scr::red : scr::text, 24.0f); }
    }
};
} // namespace xazaui
