// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Regulator clock. The two hands are the peak and the RMS level, the pendulum keeps time with the crest factor of the output.
#pragma once
#include "Xaza3D.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Left, 210, "PENDULUM: SWING = PEAKS OVER RMS, BOB LOWERED BY THE REDUCTION" };

struct Scene
{
    World w;
    float an = 0.0f, gr = 0.0f; double phase = 0.0;
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        phase += f.dt * 3.1416; gr = ease (gr, -p.meters().gainReductionDb.load(), f.dt, 0.1f); an = ease (an, 0.05f + 0.022f * f.outCrest * (f.live ? 1.0f : 0.0f), f.dt, 0.5f); w.begin (a, f, { .pitch = 0.16f, .yaw = -0.35f, .sway = 0.25f }); const float top = juce::jmin (w.ay * 0.80f, 1.75f), low = -juce::jmin (w.ay * 0.84f, 1.85f), cy = top - 0.72f; w.ground (low, mix (scr::panel, scr::text, 0.10f), 0.3f);
        const auto wood = mix (scr::panelEdge, scr::green, 0.18f); w.set (mix (wood, scr::background, 0.35f), 0.3f); w.box ({ 0, (top + low) * 0.5f, -0.32f }, { 0.78f, (top - low) * 0.5f, 0.04f }, 0.02f); w.set (wood, 0.6f); for (float s : { -1.0f, 1.0f }) w.box ({ s * 0.80f, (top + low) * 0.5f, -0.10f }, { 0.06f, (top - low) * 0.5f, 0.26f }, 0.03f); w.box ({ 0, top + 0.04f, -0.08f }, { 0.92f, 0.07f, 0.32f }, 0.04f); w.box ({ 0, low + 0.08f, -0.08f }, { 0.92f, 0.09f, 0.32f }, 0.04f);
        const V c { 0, cy, 0.02f }; w.set (mix (scr::text, scr::panel, 0.08f), 0.3f); w.rod (c - V { 0, 0, 0.25f }, c, 0.60f); w.push(); w.move (c); w.rotX (halfPi); w.set (scr::green, 1.0f); w.torus ({}, 0.61f, 0.055f, 44, 10); w.pop();
        for (int i = 0; i < 12; ++i) { const float t = tau * (float) i / 12.0f; w.hair (c + V { 0.42f * std::sin (t), 0.42f * std::cos (t), 0.01f }, c + V { 0.52f * std::sin (t), 0.52f * std::cos (t), 0.01f }, i % 3 ? 1.4f : 3.0f, scr::background); }
        auto hand = [&] (float db, float len, float t, float z, Colour col) { const float q = tau * (0.5f + 0.95f * ramp (db, -48.0f, 0.0f)); w.set (col, 0.6f); w.rod (c + V { -0.08f * std::sin (q), -0.08f * std::cos (q), z }, c + V { len * std::sin (q), len * std::cos (q), z }, t, t * 0.4f); }; hand (f.outRms, 0.32f, 0.032f, 0.04f, scr::background); hand (f.ago (0.0f).out, 0.46f, 0.022f, 0.08f, scr::red); w.set (scr::green, 1.0f); w.ball (c + V { 0, 0, 0.08f }, 0.055f);
        const V piv { 0, cy - 0.62f, -0.08f }; const float swing = an * (float) std::sin (phase), len = (piv.y - low - 0.62f) * (0.74f + 0.26f * ramp (gr, 0.0f, 8.0f)); const V d { std::sin (swing), -std::cos (swing), 0 }, b = piv + d * len; w.set (scr::green, 1.0f); w.rod (piv, b, 0.022f); w.blob (b, { 0.27f, 0.27f, 0.09f }, 28, 14); w.set (mix (scr::green, scr::background, 0.3f), 1.0f); w.blob (b + V { 0, 0, 0.03f }, { 0.18f, 0.18f, 0.08f }, 24, 12); w.set (scr::text, 0.8f); w.ball (piv, 0.045f);
        w.end (g); words (g, "CREST " + juce::String (f.outCrest, 1) + " dB", Rect (130, 14).withCentre ({ a.getCentreX(), a.getBottom() - 8.0f }), 10.5f, scr::dim);
    }
};
} // namespace xazaui
