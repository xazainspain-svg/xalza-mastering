// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Metro map: a line per region; trains carry its level and queue closer when the bus compressor pulls.
#pragma once
#include "XazaVisual.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 150, "FIVE LINES, ONE STATION: THE REDUCTION BRINGS THE TRAINS TOGETHER" };

struct Scene
{
    float go = 0.0f, gr = 0.0f;
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        gr = ease (gr, ramp (-p.meters().gainReductionDb.load(), 0.0f, 8.0f), f.dt, 0.08f); go += f.dt * (0.05f + 0.10f * f.level()); const float edge[] = { 25, 110, 400, 1500, 5500, 20000 }; const Pt hub (a.getX() + a.getWidth() * 0.72f, a.getCentreY() + 5.0f);
        for (int k = 0; k < 5; ++k)
        {
            const float y0 = a.getY() + 24.0f + (a.getHeight() - 38.0f) * (float) k / 4.0f, dy = hub.y - y0, y1 = hub.y + ((float) k - 2.0f) * 5.0f, bend = hub.x - 60.0f - std::abs (dy); const auto col = hue (k); const float lev = Frame::mean (f.out, edge[k], edge[k + 1]);
            Path l; l.startNewSubPath (a.getX() + 14.0f, y0); l.lineTo (bend, y0); l.lineTo (bend + std::abs (y1 - y0), y1); l.lineTo (a.getRight() - 14.0f, y1); l = l.createPathWithRoundedCorners (12.0f); ink (g, l, 5.0f, col);
            for (int s = 0; s < 4; ++s) { const Pt q (a.getX() + 40.0f + (bend - a.getX() - 60.0f) * ((float) s + 0.4f * (float) (k % 2)) / 4.0f, y0); dot (g, q, 5.0f, scr::background); ring (g, q, 5.0f, 2.0f, col); }
            const float len = l.getLength(), gap = 0.125f * (1.0f - 0.72f * gr); for (int t = 0; t < 4; ++t) { const float u = std::fmod (go + 0.21f * (float) k, 1.25f) - gap * (float) t; if (u <= 0.0f || u >= 1.0f || ! f.live) continue; const auto q = l.getPointAlongPath (u * len), n = l.getPointAlongPath (juce::jmin (len, u * len + 4.0f)); Path tr; const float w = 14.0f + 22.0f * lev, h = 9.0f + 5.0f * lev; tr.addRoundedRectangle (-w * 0.5f, -h * 0.5f, w, h, 4.0f); tr.applyTransform (juce::AffineTransform::rotation (std::atan2 (n.y - q.y, n.x - q.x)).translated (q)); fill (g, tr, scr::text); ink (g, tr, 1.6f, col); }
        }
        const Rect st = Rect (22.0f, 44.0f).withCentre (hub); g.setColour (scr::background); g.fillRoundedRectangle (st, 11.0f); g.setColour (scr::text); g.drawRoundedRectangle (st, 11.0f, 3.0f);
    }
};
} // namespace xazaui
