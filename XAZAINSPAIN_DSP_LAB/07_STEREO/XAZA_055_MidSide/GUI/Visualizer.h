// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Yin-yang: the border between the halves moves with the mid and side level of the output; it turns with the balance and its dots pulse with each one.
#pragma once
#include "XazaVisual.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Right, 230, "MID AND SIDE IN BALANCE: THE LARGER HALF HAS MORE LEVEL" };

struct Scene
{
    float m = 0.0f, s = 0.0f, turn = 0.0f;
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        m = ease (m, ramp (dbOf (f.mid), -48.0f, 0.0f), f.dt, 0.1f); s = ease (s, ramp (dbOf (f.side), -48.0f, 0.0f), f.dt, 0.1f); turn = ease (turn, juce::jlimit (-0.9f, 0.9f, 2.0f * f.balance), f.dt, 0.3f) ; const Pt c = a.getCentre().translated (0, -10.0f); const float R = a.getWidth() * 0.42f, t = m + s > 0.01f ? m / (m + s) : 0.5f, r1 = R * juce::jlimit (0.18f, 0.82f, t), r2 = R - r1; const auto M = scr::green, S = serB; juce::ignoreUnused (p);
        { const Graphics::ScopedSaveState st (g); g.addTransform (juce::AffineTransform::rotation (0.35f + turn, c.x, c.y)); dot (g, c, R, S); Path y; y.addCentredArc (c.x, c.y, R, R, 0, 0.0f, tau * 0.5f, true); y.addCentredArc (c.x, c.y + R - r2, r2, r2, 0, tau * 0.5f, tau, false); y.addCentredArc (c.x, c.y - R + r1, r1, r1, 0, tau * 0.5f, 0.0f, false); y.closeSubPath(); fill (g, y, M); dot (g, { c.x, c.y - R + r1 }, r1 * (0.12f + 0.28f * s), S); dot (g, { c.x, c.y + R - r2 }, r2 * (0.12f + 0.28f * m), M); }
        ring (g, c, R, 2.0f, scr::text); for (int i = 0; i < 48; ++i) { const float an = tau * (float) i / 48.0f; line (g, polar (c, R + 7.0f, an), polar (c, R + 7.0f + 12.0f * f.out[(size_t) i], an), 2.4f, mix (M, S, (float) i / 47.0f)); }
        words (g, "MID " + juce::String (juce::jmax (-99.0f, dbOf (f.mid)), 1), Rect (a.getX(), a.getBottom() - 36.0f, a.getWidth() * 0.5f, 18.0f), 14.0f, M); words (g, "SIDE " + juce::String (juce::jmax (-99.0f, dbOf (f.side)), 1), Rect (a.getCentreX(), a.getBottom() - 36.0f, a.getWidth() * 0.5f, 18.0f), 14.0f, S);
    }
};
} // namespace xazaui
