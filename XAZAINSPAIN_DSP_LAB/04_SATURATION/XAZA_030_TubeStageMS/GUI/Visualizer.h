// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Front view of a cabinet; cone excursion follows the wave of M and of S, the surround lights up with the tube colour.
#pragma once
#include "XazaVisual.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 170, "TWO SPEAKER CONES: THE *MID* AND THE *SIDE* PUSH THE AIR" };

struct Scene
{
    static std::vector<Colour> keys() { return { scr::green, serB }; }
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        for (float x = a.getX(); x < a.getRight(); x += 7.0f) { line (g, { x, a.getY() }, { x + a.getHeight() * 0.5f, a.getBottom() }, 1.0f, scr::text.withAlpha (0.05f)); line (g, { x, a.getY() }, { x - a.getHeight() * 0.5f, a.getBottom() }, 1.0f, scr::text.withAlpha (0.05f)); }
        const float heat = ramp (p.meters().colourDb.load(), -60.0f, -14.0f), R = a.getHeight() * 0.44f;
        for (int s = 0; s < 2; ++s)
        {
            const Pt c (a.getX() + a.getWidth() * (s == 0 ? 0.27f : 0.73f), a.getCentreY() + 5.0f); const auto col = s == 0 ? scr::green : serB; const float lev = ramp (dbOf ((s == 0 ? f.mid * f.mid : f.side * f.side)), -54.0f, -10.0f), push = lev * std::sin ((float) f.time * 40.0f);
            for (int k = 3; k > 0; --k) ring (g, c, R + (8.0f + 26.0f * lev) * (float) k, 2.0f, col.withAlpha (0.55f * lev / (float) k)); dot (g, c, R, mix (scr::background, scr::text, 0.12f)); ring (g, c, R - 3.0f, 5.0f, mix (scr::panelEdge, scr::red, heat)); for (int k = 0; k < 8; ++k) dot (g, polar (c, R - 3.0f, tau * (float) k / 8.0f), 2.4f, scr::text.withAlpha (0.6f));
            for (int k = 0; k < 9; ++k) { const float u = (float) k / 9.0f, r = (R - 10.0f) * (1.0f - u * (0.62f + 0.10f * push)); dot (g, c, r, mix (mix (scr::background, col, 0.10f), col, u * (0.35f + 0.45f * lev))); ring (g, c, r, 0.8f, scr::background.withAlpha (0.6f)); }
            const float cap = R * (0.24f + 0.07f * push); g.setGradientFill (juce::ColourGradient (mix (col, scr::text, 0.5f), c.x - cap * 0.4f, c.y - cap * 0.6f, mix (col, scr::background, 0.4f), c.x + cap, c.y + cap, true)); g.fillEllipse (disc (c, cap)); words (g, s == 0 ? "MID" : "SIDE", Rect (60, 14).withCentre (c.translated ((s == 0 ? -1.0f : 1.0f) * (R + 78.0f), 0)), 15.0f, col);
        }
    }
};
} // namespace xazaui
