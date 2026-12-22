// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Hexagon with a corner per measurement: level in, peaks in, reduction, detector, peaks out, level out.
#pragma once
#include "XazaVisual.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Right, 230, "SIX MEASUREMENTS, ONE SHAPE; THE LIT FACE IS THE MODE" };

struct Scene
{
    float v[6] {}, spin = 0.0f;
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        const Pt c = a.getCentre(); const float R = a.getWidth() * 0.34f; const int mode = (int) value (p, "mode"); spin = ease (spin, (float) mode * tau / 3.0f, f.dt, 0.2f); auto& m = p.meters();
        const float to[] = { f.inLevel(), f.inCrest / 20.0f, ramp (-m.gainReductionDb.load(), 0.0f, 12.0f), ramp (m.detectorDb.load(), -48.0f, 0.0f), f.outCrest / 20.0f, f.level() }; const char* names[] = { "IN", "IN CREST", "REDUCTION", "DETECTOR", "OUT CREST", "OUT" };
        for (int i = 0; i < 6; ++i) v[i] = ease (v[i], unit (to[i]), f.dt, 0.06f);
        auto hex = [&] (auto r) { auto q = trace (6, [&] (int i) { return polar (c, r (i), tau * (float) i / 6.0f + tau / 12.0f); }); q.closeSubPath(); return q; };
        for (int k = 0; k < 3; ++k) { Path face_; face_.startNewSubPath (c); for (int i = 0; i < 3; ++i) face_.lineTo (polar (c, R, spin - tau * (float) mode / 3.0f + tau * (float) (2 * k + i) / 6.0f + tau / 12.0f)); face_.closeSubPath(); fill (g, face_, hue (k).withAlpha (k == mode ? 0.34f : 0.07f)); }
        for (int k = 1; k <= 4; ++k) ink (g, hex ([&] (int) { return R * (float) k / 4.0f; }), k == 4 ? 1.6f : 0.7f, scr::text.withAlpha (k == 4 ? 0.6f : 0.18f));
        const auto shape = hex ([&] (int i) { return R * (0.08f + 0.92f * v[i]); }); fill (g, shape, scr::green.withAlpha (0.35f)); ink (g, shape, 2.2f, scr::green);
        for (int i = 0; i < 6; ++i) { const float an = tau * (float) i / 6.0f + tau / 12.0f; dot (g, polar (c, R * (0.08f + 0.92f * v[i]), an), 3.4f, scr::text); const auto q = polar (c, R + 17.0f, an); words (g, names[i], Rect (74, 12).withCentre ({ juce::jlimit (a.getX() + 34.0f, a.getRight() - 34.0f, q.x), q.y + (i == 0 || i == 5 ? -4.0f : (i == 2 || i == 3 ? 4.0f : 14.0f)) }), 9.0f, scr::dim); }
    }
};
} // namespace xazaui
