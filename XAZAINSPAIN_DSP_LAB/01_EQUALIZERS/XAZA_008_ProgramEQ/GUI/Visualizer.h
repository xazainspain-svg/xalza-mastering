// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Art deco fan: each blade is a band; the gold tips show how far the programme curve lifted or lowered it.
#pragma once
#include "XazaVisual.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 170, "FAN OF THE OUTPUT SPECTRUM, LOW ON THE LEFT, HIGH ON THE RIGHT" };

struct Scene
{
    void draw (Graphics& g, Rect a, const Frame& f, auto&)
    {
        const Pt c (a.getCentreX(), a.getBottom() + 28.0f); const float R = a.getHeight() + 14.0f, sx = a.getWidth() * 0.46f / R;
        auto at = [&] (float r, float an) { const auto q = polar (c, r, an); return Pt (c.x + (q.x - c.x) * sx, q.y); };
        for (int i = 0; i < Frame::bands; ++i)
        {
            const float a0 = -1.36f + 2.72f * (float) i / 48.0f, a1 = a0 + 2.72f / 48.0f * 0.82f, r = 46.0f + (R - 62.0f) * std::pow (f.out[(size_t) i], 0.8f), d = juce::jlimit (-1.0f, 1.0f, f.gain[(size_t) i] / 12.0f) * 16.0f;
            Path b; b.startNewSubPath (at (40.0f, a0)); b.lineTo (at (r, a0)); b.lineTo (at (r + 5.0f, (a0 + a1) * 0.5f)); b.lineTo (at (r, a1)); b.lineTo (at (40.0f, a1)); b.closeSubPath(); fill (g, b, i % 2 ? scr::green.withAlpha (0.85f) : mix (scr::green, scr::background, 0.35f));
            Path t; t.addQuadrilateral (at (r + 8, a0).x, at (r + 8, a0).y, at (r + 8 + std::abs (d) + 1.5f, a0).x, at (r + 8 + std::abs (d) + 1.5f, a0).y, at (r + 8 + std::abs (d) + 1.5f, a1).x, at (r + 8 + std::abs (d) + 1.5f, a1).y, at (r + 8, a1).x, at (r + 8, a1).y); fill (g, t, d >= 0 ? serA : scr::red);
        }
        for (int k = 0; k < 3; ++k) { auto arc = trace (60, [&] (int i) { return at (30.0f + 4.0f * (float) k, -1.4f + 2.8f * (float) i / 59.0f); }); ink (g, arc, 1.4f, serA.withAlpha (0.9f - 0.25f * (float) k)); }
    }
};
} // namespace xazaui
