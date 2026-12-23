// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Short-term loudness built as a round wall, solid at the sweep hand and sinking into the dark behind it.
#pragma once
#include "Xaza3D.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Right, 270, "LOUDNESS RADAR: ONE TURN IS ONE MINUTE, HEIGHT IS LOUDNESS, THE HOOP IS THE TARGET" };

struct Scene
{
    World w;
    std::vector<float> turn = std::vector<float> (180, -200.0f); int last = -1;
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        const float now = p.engine.readings.shortTerm.load(), target = (float) p.currentTarget().lufs; const double t = std::fmod (f.time, 60.0); const int cur = (int) (t * 3.0) % 180; if (f.live) { if (cur != last) { last = cur; turn[(size_t) ((cur + 1) % 180)] = -200.0f; } turn[(size_t) cur] = now; } auto high = [&] (float q) { return 0.04f + 0.80f * ramp (q, target - 18.0f, target + 9.0f); };
        w.begin (a, f, { .pitch = 0.82f, .yaw = 0.0f, .sway = 0.30f, .lift = 0.12f }); w.base (-0.16f, 0.25f); w.set (mix (scr::panelEdge, scr::text, 0.15f), 0.5f); w.rod ({ 0, -0.15f, 0 }, { 0, -0.02f, 0 }, 0.95f); w.set (mix (scr::panel, scr::background, 0.3f), 0.5f); w.rod ({ 0, -0.02f, 0 }, { 0, 0, 0 }, 0.92f); for (int k = 0; k < 12; ++k) { const float an = tau * (float) k / 12.0f; const V d { std::sin (an), 0.006f, -std::cos (an) }; w.hair (V { d.x * 0.36f, 0.006f, d.z * 0.36f }, V { d.x * 0.90f, 0.006f, d.z * 0.90f }, k % 3 ? 1.0f : 2.0f, scr::dim); }
        for (int i = 0; i < 180; ++i) { const float q = turn[(size_t) i]; if (q < -100.0f) continue; const float age = (float) ((cur - i + 180) % 180) / 180.0f, h = high (q), a0 = tau * (float) i / 180.0f, a1 = tau * ((float) i + 1.0f) / 180.0f; const auto col = mix (q > target + 1.0f ? scr::red : q > target - 1.0f ? scr::green : serB, scr::panel, 0.75f * age); w.set (col, 0.5f, 0.25f * (1.0f - age)); auto P = [&] (float an, float r, float y) { return V { r * std::sin (an), y, -r * std::cos (an) }; }; w.quad (P (a0, 0.50f, h), P (a1, 0.50f, h), P (a1, 0.80f, h), P (a0, 0.80f, h)); w.quad (P (a0, 0.80f, 0), P (a1, 0.80f, 0), P (a1, 0.80f, h), P (a0, 0.80f, h)); w.quad (P (a1, 0.50f, 0), P (a0, 0.50f, 0), P (a0, 0.50f, h), P (a1, 0.50f, h)); w.quad (P (a1, 0.80f, 0), P (a1, 0.50f, 0), P (a1, 0.50f, h), P (a1, 0.80f, h)); w.quad (P (a0, 0.50f, 0), P (a0, 0.80f, 0), P (a0, 0.80f, h), P (a0, 0.50f, h)); }
        const float ty = high (target); w.set (scr::text, 0.8f, 0.2f); for (int k = 0; k < 36; ++k) { const float a0 = tau * (float) k / 36.0f, a1 = a0 + 0.10f; w.rod ({ 0.86f * std::sin (a0), ty, -0.86f * std::cos (a0) }, { 0.86f * std::sin (a1), ty, -0.86f * std::cos (a1) }, 0.014f); } const float an = tau * (float) (t / 60.0); w.set (scr::text, 0.8f, 0.4f); w.rod ({ 0, 0.30f, 0 }, { 0.90f * std::sin (an), 0.88f, -0.90f * std::cos (an) }, 0.022f, 0.012f); w.set (mix (scr::panelEdge, scr::text, 0.35f), 0.9f); w.lathe ({}, { { 0.30f, 0.0f }, { 0.28f, 0.14f }, { 0.20f, 0.20f }, { 0.0f, 0.22f } }, 32); w.end (g);
        words (g, now < -100.0f ? "--" : juce::String (now, 1), Rect (a.getWidth(), 34).withCentre ({ a.getCentreX(), a.getBottom() - 46.0f }), 30.0f, scr::text); words (g, juce::String (p.currentTarget().name).toUpperCase() + "  " + juce::String (juce::roundToInt (target)) + " LUFS", Rect (a.getWidth(), 16).withCentre ({ a.getCentreX(), a.getBottom() - 16.0f }), 12.0f, scr::dim);
    }
};
} // namespace xazaui
