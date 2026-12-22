// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Back wave: level before. Front wave: level after. The calmer the front, the more even the voice; the anchor chain is the gain reduction.
#pragma once
#include "XazaVisual.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 150, "THE BOAT RIDES THE LEVELLED SEA; THE SWELL BEHIND IS THE RAW VOICE" };

struct Scene
{
    float yb = 0.0f, tilt = 0.0f, gr = 0.0f;
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        gr = ease (gr, std::abs (p.meters().gainReductionDb.load()), f.dt, 0.08f); auto level = [&] (float x, bool out) { float s = 0.0f; for (int k = 0; k < 5; ++k) { const auto& q = f.ago (0.06f * (float) k + 5.0f * (1.0f - (x - a.getX()) / a.getWidth())); s += ramp (out ? q.out : q.in, -48.0f, 0.0f); } return s / 5.0f; }; auto Y = [&] (float x, bool out) { return a.getBottom() - 14.0f - (a.getHeight() - 62.0f) * level (x, out) + 3.0f * std::sin (x * 0.045f + (float) f.time * (out ? 1.6f : -1.1f)); };
        dot (g, { a.getRight() - 74.0f, a.getY() + 30.0f }, 13.0f, serA.withAlpha (0.9f)); for (int k = 0; k < 2; ++k) { const bool out = k == 1; auto w = trace (111, [&] (int i) { const float x = a.getX() - 6.0f + (a.getWidth() + 12.0f) * (float) i / 110.0f; return Pt (x, Y (x, out)); }); auto body = w; body.lineTo (a.getRight() + 6.0f, a.getBottom() + 6.0f); body.lineTo (a.getX() - 6.0f, a.getBottom() + 6.0f); body.closeSubPath(); fill (g, body, out ? scr::green.withAlpha (0.55f) : serB.withAlpha (0.28f)); ink (g, w, out ? 2.6f : 1.4f, out ? scr::green : serB); }
        const float bx = a.getX() + a.getWidth() * 0.62f, y1 = Y (bx, true), sl = std::atan ((Y (bx + 26.0f, true) - Y (bx - 26.0f, true)) / 52.0f); yb = yb == 0.0f ? y1 : ease (yb, y1, f.dt, 0.08f); tilt = ease (tilt, juce::jlimit (-0.5f, 0.5f, sl), f.dt, 0.12f); const Graphics::ScopedSaveState st (g); g.addTransform (juce::AffineTransform::rotation (tilt).translated (bx, yb - 2.0f)); line (g, { -26.0f, 6.0f }, { -26.0f, 8.0f + 5.0f * gr }, 2.0f, scr::text.withAlpha (0.7f)); dot (g, { -26.0f, 9.0f + 5.0f * gr }, 3.6f, scr::red); Path hull; hull.startNewSubPath (-34, -7); hull.lineTo (36, -7); hull.quadraticTo (28, 9, 14, 10); hull.lineTo (-20, 10); hull.quadraticTo (-31, 8, -34, -7); hull.closeSubPath(); fill (g, hull, scr::red); g.setColour (scr::text); g.fillRect (-1.0f, -54.0f, 2.4f, 47.0f); Path sail; sail.startNewSubPath (4, -52); sail.quadraticTo (30, -28, 29, -12); sail.lineTo (4, -12); sail.closeSubPath(); sail.startNewSubPath (-4, -46); sail.quadraticTo (-22, -24, -22, -12); sail.lineTo (-4, -12); sail.closeSubPath(); fill (g, sail, scr::text);
    }
};
} // namespace xazaui
