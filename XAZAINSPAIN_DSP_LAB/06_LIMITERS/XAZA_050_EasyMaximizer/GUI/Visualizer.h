// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// One gesture: the sun climbs over the hills with the output level and its rays are the output bands.
#pragma once
#include "XazaVisual.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 150, "SUNRISE: THE LOUDER THE MIX, THE HIGHER THE SUN; RAYS = SPECTRUM" };

struct Scene
{
    float up = 0.0f;
    void draw (Graphics& g, Rect a, const Frame& f, auto&)
    {
        up = ease (up, f.level(), f.dt, 0.4f); const Pt c (a.getCentreX(), a.getBottom() - 6.0f - (a.getHeight() - 74.0f) * up); const float R = 36.0f; glow (g, c, a.getWidth() * 0.4f, scr::green.withAlpha (0.30f * up + 0.05f));
        for (int i = 0; i < 48; ++i) { const float an = -2.0f + 4.0f * (float) i / 47.0f, v = f.out[(size_t) i], r0 = R + 9.0f, r1 = r0 + 6.0f + 135.0f * std::pow (v, 1.3f); Path ray; const float w = 0.024f; const auto p0 = polar (c, r0, an - w), p1 = polar (c, r0, an + w), p2 = polar (c, r1, an); ray.addTriangle (p0, p1, p2); fill (g, ray, i % 2 ? scr::green : serA); }
        dot (g, c, R, scr::green); for (float s : { -1.0f, 1.0f }) { dot (g, c.translated (s * 12.0f, -6.0f), 3.4f, scr::background); } Path sm; sm.addCentredArc (c.x, c.y + 1.0f, 15.0f, 8.0f + 7.0f * up, 0, halfPi + 0.25f, halfPi * 3.0f - 0.25f, true); ink (g, sm, 3.0f, scr::background);
        for (int k = 0; k < 3; ++k) { auto hill = trace (61, [&] (int i) { const float u = (float) i / 60.0f; return Pt (a.getX() - 8.0f + (a.getWidth() + 16.0f) * u, a.getBottom() - 30.0f + 11.0f * (float) k - 11.0f * std::sin (u * (7.0f + 2.5f * (float) k) + 1.8f * (float) k)); }); hill.lineTo (a.getRight() + 8.0f, a.getBottom() + 8.0f); hill.lineTo (a.getX() - 8.0f, a.getBottom() + 8.0f); hill.closeSubPath(); fill (g, hill, mix (mix (scr::background, serC, 0.55f), scr::text, 0.10f * (float) k)); }
    }
};
} // namespace xazaui
