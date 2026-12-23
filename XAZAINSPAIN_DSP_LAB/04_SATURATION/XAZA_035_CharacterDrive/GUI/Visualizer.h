// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Four gum bubbles, one per personality; the one in use inflates with the level and its skin follows the output wave.
#pragma once
#include "Xaza3D.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 160, "BUBBLE GUM: SIZE = OUTPUT, WOBBLE = DISTORTION ADDED" };

struct Scene
{
    World w;
    float s[4] {}, r = 0.0f;
    static float soft (const Frame& f, float m) { const int c = 20 + (int) (m * 460.0f); float v = 0.0f; for (int j = -16; j <= 16; ++j) v += f.outL[(size_t) (c + j)] * (1.0f - std::abs ((float) j) / 17.0f); return v / 10.0f; }
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        const int style = juce::jlimit (0, 3, (int) value (p, "style")); r = ease (r, f.level(), f.dt, 0.07f); const float add = ramp (p.meters().colourDb.load(), -60.0f, -10.0f); w.begin (a, f, { .pitch = 0.22f, .yaw = 0.0f, .sway = 0.06f, .lift = -0.06f, .size = 0.88f }); w.base (-0.85f, 0.45f); std::array<float, 33> skin {}; for (int i = 0; i < 33; ++i) skin[(size_t) i] = soft (f, (float) i / 32.0f);
        for (int k = 0; k < 4; ++k)
        {
            s[k] = ease (s[k], k == style ? 1.0f : 0.0f, f.dt, 0.15f); const float R = 0.24f + s[k] * (0.12f + 0.48f * r), x = w.ax * (-0.72f + 0.48f * (float) k); const V c { x, -0.80f + R * 1.05f, 0 }; w.set (mix (scr::dim, hue (k), 0.35f + 0.65f * s[k]), 1.0f, 0.06f);
            const int nu = 36, nv = 22; w.mesh (nu, nv, [&] (int i, int j) { const float an = tau * (float) i / (float) nu, b = 3.14159f * (float) j / (float) (nv - 1), m = std::abs (1.0f - 2.0f * (float) i / (float) nu), e = juce::jlimit (-0.32f, 0.32f, s[k] * std::sin (b) * (0.2f + 1.0f * add) * (skin[(size_t) (int) (m * 32.0f)] * std::cos (b * 3.0f) + 0.05f * std::sin (5.0f * an + 4.0f * b + (float) f.time * 4.0f))), q = R * (1.0f + e); return c + V { q * std::sin (b) * std::sin (an), q * std::cos (b), q * std::sin (b) * std::cos (an) }; }, nullptr, true, false);
        }
        w.end (g); if (auto* q = dynamic_cast<juce::AudioParameterChoice*> (p.state.getParameter ("style"))) for (int k = 0; k < 4; ++k) w.label (g, { w.ax * (-0.72f + 0.48f * (float) k), -0.98f, 0.0f }, q->choices[k].toUpperCase(), 10.5f, k == style ? scr::text : scr::dim, 0.0f, -2.0f);
    }
};
} // namespace xazaui
