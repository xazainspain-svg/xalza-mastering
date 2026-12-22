// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Regulator clock. The two hands are the peak and the RMS level, the pendulum keeps time with the crest factor of the output.
#pragma once
#include "XazaVisual.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Left, 210, "PENDULUM: SWING = PEAKS OVER RMS, BOB LOWERED BY THE REDUCTION" };

struct Scene
{
    float an = 0.0f, gr = 0.0f; double phase = 0.0;
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        phase += f.dt * 3.1416; gr = ease (gr, -p.meters().gainReductionDb.load(), f.dt, 0.1f); an = ease (an, 0.05f + 0.026f * f.outCrest * (f.live ? 1.0f : 0.0f), f.dt, 0.5f);
        const float r = juce::jmin (a.getWidth() * 0.33f, a.getHeight() * 0.18f); const Pt c (a.getCentreX(), a.getY() + 26.0f + r); ring (g, c, r, 3.0f, scr::green); ring (g, c, r - 5.0f, 0.8f, scr::green.withAlpha (0.6f));
        for (int i = 0; i < 12; ++i) line (g, polar (c, r - (i % 3 ? 11.0f : 15.0f), tau * (float) i / 12.0f), polar (c, r - 7.0f, tau * (float) i / 12.0f), i % 3 ? 1.0f : 2.2f, scr::text);
        auto hand = [&] (float db, float len, float t, Colour col) { line (g, polar (c, -8.0f, tau * (0.5f + 0.95f * ramp (db, -48.0f, 0.0f))), polar (c, len, tau * (0.5f + 0.95f * ramp (db, -48.0f, 0.0f))), t, col); }; hand (f.outRms, r * 0.52f, 3.2f, scr::text); hand (f.ago (0.0f).out, r * 0.78f, 1.8f, scr::green); dot (g, c, 4.0f, scr::green);
        const Pt pivot (c.x, c.y + r + 8.0f); const float swing = an * (float) std::sin (phase), len = (a.getBottom() - pivot.y - 62.0f) * (0.76f + 0.24f * ramp (gr, 0.0f, 8.0f)); auto at = [&] (float d) { return Pt (pivot.x + d * std::sin (swing), pivot.y + d * std::cos (swing)); };
        ink (g, trace (30, [&] (int i) { const float t = -0.45f + 0.9f * (float) i / 29.0f; return Pt (pivot.x + (len + 32.0f) * std::sin (t), pivot.y + (len + 32.0f) * std::cos (t)); }), 1.0f, scr::panelEdge);
        line (g, pivot, at (len), 2.6f, scr::green); glow (g, at (len), 34.0f, scr::green.withAlpha (0.3f)); dot (g, at (len), 18.0f, scr::green); dot (g, at (len), 12.0f, mix (scr::green, scr::background, 0.35f)); dot (g, pivot, 4.0f, scr::text);
        words (g, "CREST " + juce::String (f.outCrest, 1) + " dB", Rect (130, 14).withCentre ({ c.x, a.getBottom() - 8.0f }), 10.5f, scr::dim);
    }
};
} // namespace xazaui
