// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// The water line is the main spectrum; every duck floats on its region and goes under by the cut applied there.
#pragma once
#include "XazaVisual.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 160, "DUCKS ON THE POND: THEY DIVE IN THE BANDS WHERE THE GUIDE SIGNAL ENTERS" };

struct Scene
{
    float d[9] {}, y[9] {};
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        const int n = juce::jmax (1, p.engine.numBandsUsed.load()); auto surface = [&] (float x) { const float b = 47.0f * unit ((x - a.getX()) / a.getWidth()); return a.getBottom() - 22.0f - (a.getHeight() - 78.0f) * Frame::at (f.out, b) + 2.5f * std::sin (x * 0.05f + (float) f.time * 2.2f); };
        auto wave = [&] (float dy) { auto w = trace (121, [&] (int i) { const float x = a.getX() + a.getWidth() * (float) i / 120.0f; float s = 0; for (int k = -3; k <= 3; ++k) s += surface (x + 12.0f * (float) k); return Pt (x, s / 7.0f + dy); }); w.lineTo (a.getRight(), a.getBottom() + 4); w.lineTo (a.getX(), a.getBottom() + 4); w.closeSubPath(); return w; };
        fill (g, wave (0.0f), scr::green.withAlpha (0.35f));
        for (int k = 0; k < 9; ++k)
        {
            const float u = ((float) k + 0.5f) / 9.0f, x = a.getX() + a.getWidth() * u; float cut = 0.0f; for (int i = k * n / 9; i < juce::jmax (k * n / 9 + 1, (k + 1) * n / 9) && i < n; ++i) cut = juce::jmin (cut, p.engine.cutDb[(size_t) i].load()); d[k] = ease (d[k], ramp (-cut, 0.2f, 12.0f), f.dt, 0.08f); float s = 0; for (int q = -3; q <= 3; ++q) s += surface (x + 12.0f * (float) q); y[k] = ease (y[k], s / 7.0f, f.dt, 0.12f);
            Path b; b.startNewSubPath (-22, -2); b.lineTo (-30, -12); b.cubicTo (-20, -8, -8, -9, 2, -9); b.cubicTo (2, -14, 1, -28, 13, -28); b.cubicTo (23, -28, 24, -16, 18, -12); b.cubicTo (26, 2, 14, 10, 0, 10); b.cubicTo (-12, 10, -20, 6, -22, -2); b.closeSubPath(); Path bill; bill.addTriangle (21, -22, 34, -18, 20, -15); Path wing; wing.startNewSubPath (-14, -3); wing.quadraticTo (-2, 9, 8, -3);
            const auto t = juce::AffineTransform::rotation (d[k] * 1.1f + 0.05f * std::sin ((float) f.time * 2.0f + (float) k)).translated (x, y[k] - 6.0f + 36.0f * d[k]); for (auto* q : { &b, &bill, &wing }) q->applyTransform (t); fill (g, b, serA); fill (g, bill, scr::red); ink (g, wing, 1.6f, mix (serA, scr::background, 0.5f)); dot (g, Pt (15, -21).transformedBy (t), 1.9f, scr::background); if (d[k] > 0.15f) for (int q = 1; q < 3; ++q) { g.setColour (scr::text.withAlpha (0.5f * d[k] / (float) q)); g.drawEllipse (Rect (44.0f * (float) q, 9.0f * (float) q).withCentre ({ x, y[k] }), 1.2f); }
        }
        fill (g, wave (7.0f), scr::green.withAlpha (0.45f)); ink (g, wave (7.0f), 1.0f, scr::text.withAlpha (0.35f));
    }
};
} // namespace xazaui
