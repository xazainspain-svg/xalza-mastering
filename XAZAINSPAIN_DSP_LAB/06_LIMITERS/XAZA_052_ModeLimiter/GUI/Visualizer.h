// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Attitude ball. The horizon stands level at -14 LUFS short-term and centred stereo; the model plane above banks with it.
#pragma once
#include "Xaza3D.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Right, 270, "FLIGHT DECK: PITCH = LOUDNESS, ROLL = STEREO BALANCE, LEFT TUBE = REDUCTION" };

struct Scene
{
    World w;
    float pitch = 0.0f, roll = 0.0f, gr = 0.0f;
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        const float lufs = p.meters().shortTermLufs.load(); pitch = ease (pitch, juce::jlimit (-14.0f, 14.0f, lufs + 14.0f), f.dt, 0.25f); roll = ease (roll, juce::jlimit (-0.7f, 0.7f, f.balance * 1.6f), f.dt, 0.3f); gr = ease (gr, -p.meters().grDb.load(), f.dt, 0.05f); w.begin (a, f, { .pitch = 0.18f, .yaw = 0.0f, .sway = 0.22f }); const V c { 0.08f, -0.25f, 0 }; const float R = 0.62f;
        w.push(); w.move (c); w.rotZ (-roll); w.rotX (pitch * 0.055f); const auto sky = mix (scr::background, serB, 0.70f), land = mix (scr::background, scr::green, 0.62f); for (int half = 0; half < 2; ++half) { w.set (half ? land : sky, 0.7f); w.mesh (36, 10, [&] (int i, int j) { const float an = tau * (float) i / 36.0f, b = halfPi * (float) j / 9.0f; return V { R * std::sin (b) * std::sin (an), R * std::cos (b) * (half ? -1.0f : 1.0f), R * std::sin (b) * std::cos (an) }; }, nullptr, true, false); }
        for (int k = -4; k <= 4; ++k) { const float b = 0.22f * (float) k, r = (R + 0.006f) * std::cos (b), wide = k == 0 ? 3.14159f : (k % 2 ? 0.20f : 0.36f); std::vector<V> q; for (int i = 0; i <= (k ? 8 : 60); ++i) { const float an = wide * (2.0f * (float) i / (k ? 8.0f : 60.0f) - 1.0f); q.push_back ({ r * std::sin (an), (R + 0.006f) * std::sin (b), r * std::cos (an) }); } w.wire (q, k ? 1.6f : 3.0f, scr::text); } w.pop();
        w.push(); w.move (c); w.rotX (halfPi); w.set (mix (scr::panelEdge, scr::text, 0.22f), 0.9f); w.torus ({}, R + 0.13f, 0.085f, 48, 10); w.pop(); for (int k = -3; k <= 3; ++k) { const float an = 0.35f * (float) k; w.hair (c + V { (R + 0.09f) * std::sin (an), (R + 0.09f) * std::cos (an), 0.09f }, c + V { (R + 0.19f) * std::sin (an), (R + 0.19f) * std::cos (an), 0.08f }, k ? 1.6f : 3.2f, scr::text); }
        w.set (scr::red, 0.7f, 0.2f); for (float s : { -1.0f, 1.0f }) w.box (c + V { s * 0.30f, 0, R + 0.08f }, { 0.15f, 0.014f, 0.014f }); w.ball (c + V { 0, 0, R + 0.08f }, 0.028f);
        w.push(); w.move ({ 0.08f, 1.05f, 0 }); w.rotY (0.35f * std::sin ((float) f.time * 0.4f)); w.rotZ (-roll); w.rotX (-pitch * 0.045f); w.set (scr::text, 0.8f); w.blob ({}, { 0.075f, 0.075f, 0.46f }, 18, 13); w.set (scr::red, 0.8f); w.box ({ 0, 0, 0.02f }, { 0.60f, 0.012f, 0.10f }, 0.01f); w.box ({ 0, 0.02f, -0.38f }, { 0.22f, 0.010f, 0.06f }); w.box ({ 0, 0.11f, -0.39f }, { 0.010f, 0.10f, 0.06f }); w.set (serB, 1.0f, 0.2f); w.blob ({ 0, 0.06f, 0.16f }, { 0.045f, 0.045f, 0.11f }, 12, 8); w.pop();
        const float x = -0.88f, y0 = c.y - 0.62f, H = 1.24f; w.set (scr::red, 0.7f, 0.35f); w.rod ({ x, y0 + H - H * juce::jmax (0.01f, ramp (gr, 0.0f, 12.0f)), 0 }, { x, y0 + H, 0 }, 0.05f); w.set (scr::text.withAlpha (0.20f), 1.0f); w.rod ({ x, y0, 0 }, { x, y0 + H, 0 }, 0.075f); w.set (mix (scr::panelEdge, scr::text, 0.3f), 0.9f); for (float y : { y0 - 0.04f, y0 + H + 0.04f }) w.rod ({ x, y - 0.03f, 0 }, { x, y + 0.03f, 0 }, 0.095f);
        w.end (g); words (g, lufs < -90.0f ? "-- LUFS" : juce::String (lufs, 1) + " LUFS", Rect (140, 22).withCentre ({ a.getCentreX(), a.getBottom() - 40.0f }), 20.0f, scr::text); words (g, "GR " + juce::String (-gr, 1) + " dB", Rect (120, 14).withCentre ({ a.getCentreX(), a.getBottom() - 18.0f }), 12.0f, scr::dim);
    }
};
} // namespace xazaui
