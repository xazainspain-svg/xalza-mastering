// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// A corner per measurement: level in, peaks in, reduction, detector, peaks out, level out. The same six stand below as columns.
#pragma once
#include "Xaza3D.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Right, 230, "SIX MEASUREMENTS: THE CRYSTAL AND ITS COLUMNS; THE LIT FACE IS THE MODE" };

struct Scene
{
    World w;
    float v[6] {};
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        const int mode = (int) value (p, "mode"); auto& m = p.meters(); const float to[] = { f.inLevel(), f.inCrest / 20.0f, ramp (-m.gainReductionDb.load(), 0.0f, 12.0f), ramp (m.detectorDb.load(), -48.0f, 0.0f), f.outCrest / 20.0f, f.level() }; const char* names[] = { "IN", "IN CREST", "REDUCTION", "DETECTOR", "OUT CREST", "OUT" };
        for (int i = 0; i < 6; ++i) v[i] = ease (v[i], unit (to[i]), f.dt, 0.06f);
        w.begin (a, f, { .pitch = 0.42f, .yaw = 0.0f, .sway = 0.35f }); w.base (-1.55f, 0.35f); const float R = 0.74f, up = 0.72f; auto cor = [&] (int i, float r, float z) { const float an = tau * (float) i / 6.0f + tau / 12.0f; return V { r * std::sin (an), up + r * std::cos (an), z }; };
        for (int k = 0; k < 3; ++k) { Path q; q.startNewSubPath (0, up); for (int i = 0; i < 3; ++i) { const auto c = cor (2 * k + i, R, 0); q.lineTo (c.x, c.y); } q.closeSubPath(); w.push(); w.move ({ 0, 0, k == mode ? -0.30f : -0.38f }); w.set (mix (scr::panel, hue (k), k == mode ? 0.75f : 0.22f), 0.6f, k == mode ? 0.35f : 0.0f); w.slab (q, 0.14f); w.pop(); }
        for (int k = 1; k <= 4; ++k) { std::vector<V> h; for (int i = 0; i < 6; ++i) h.push_back (cor (i, R * (float) k / 4.0f, -0.21f)); w.wire (h, k == 4 ? 2.0f : 0.8f, scr::text.withAlpha (k == 4 ? 0.8f : 0.3f), true); }
        w.set (scr::green.withAlpha (0.82f), 1.0f, 0.08f); const V top { 0, up, 0.42f + 0.2f * f.level() }; for (int i = 0; i < 6; ++i) w.tri (cor (i, R * (0.08f + 0.92f * v[i]), -0.12f), cor ((i + 1) % 6, R * (0.08f + 0.92f * v[(i + 1) % 6]), -0.12f), top);
        for (int i = 0; i < 6; ++i) { const auto c = cor (i, R * (0.08f + 0.92f * v[i]), -0.12f); w.hair (c, top, 1.6f, mix (scr::green, scr::text, 0.7f)); w.set (scr::text, 0.9f); w.ball (c, 0.045f); }
        for (int i = 0; i < 6; ++i) { const float an = tau * (float) i / 6.0f + tau / 12.0f, h = 0.05f + 1.15f * v[i]; const V b { 0.56f * std::sin (an), -1.55f, 0.56f * std::cos (an) }; w.set (hue (i / 2), 0.7f, 0.05f); w.rod (b, b + V { 0, h, 0 }, 0.17f); }
        w.end (g); for (int i = 0; i < 6; ++i) { const auto q = w.at (cor (i, R + 0.17f, -0.2f)); words (g, names[i], Rect (74, 12).withCentre ({ juce::jlimit (a.getX() + 34.0f, a.getRight() - 34.0f, q.x), q.y + (i == 0 || i == 5 ? -4.0f : (i == 2 || i == 3 ? 4.0f : 14.0f)) }), 9.0f, scr::dim); }
    }
};
} // namespace xazaui
