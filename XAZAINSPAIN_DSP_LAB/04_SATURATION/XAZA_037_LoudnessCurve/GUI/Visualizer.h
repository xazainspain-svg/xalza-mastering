// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Inflation: RMS of the output fills the balloon while the small dashed outline is the size the input would have.
#pragma once
#include "XazaVisual.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Right, 230, "THE BALLOON GROWS WITH THE LOUDNESS, THE GAUGE WITH THE PEAKS" };

struct Scene
{
    float in = 0.0f, out = 0.0f;
    void draw (Graphics& g, Rect a, const Frame& f, auto&)
    {
        in = ease (in, f.inLevel(), f.dt, 0.12f); out = ease (out, f.level(), f.dt, 0.12f); const float maxR = juce::jmin (a.getWidth() * 0.42f, a.getHeight() * 0.30f), sway = 5.0f * std::sin ((float) f.time * 1.1f); const Pt knot (a.getCentreX() + sway, a.getY() + a.getHeight() * 0.72f);
        auto shape = [&] (float v) { const float r = maxR * (0.22f + 0.78f * v), h = r * 1.2f; const Pt c (knot.x, knot.y - h * 1.04f); Path q; q.startNewSubPath (knot); q.cubicTo (c.x - r * 0.35f, c.y + h * 0.85f, c.x - r, c.y + h * 0.42f, c.x - r, c.y - h * 0.08f); q.cubicTo (c.x - r, c.y - h * 0.68f, c.x - r * 0.52f, c.y - h, c.x, c.y - h); q.cubicTo (c.x + r * 0.52f, c.y - h, c.x + r, c.y - h * 0.68f, c.x + r, c.y - h * 0.08f); q.cubicTo (c.x + r, c.y + h * 0.42f, c.x + r * 0.35f, c.y + h * 0.85f, knot.x, knot.y); q.closeSubPath(); return std::pair<Path, Rect> (q, Rect (2 * r, 2 * h).withCentre (c)); };
        ink (g, trace (24, [&] (int i) { const float u = (float) i / 23.0f; return Pt (knot.x - sway * u + 6.0f * std::sin (u * 7.0f + (float) f.time) * (1.0f - u), knot.y + 6.0f + u * (a.getBottom() - knot.y - 50.0f)); }), 1.4f, scr::text.withAlpha (0.7f));
        const auto [b, r] = shape (out); g.setGradientFill (juce::ColourGradient (mix (scr::green, juce::Colours::white, 0.55f), r.getX() + r.getWidth() * 0.32f, r.getY() + r.getHeight() * 0.25f, mix (scr::green, scr::red, 0.35f * out), r.getRight(), r.getBottom(), true)); g.fillPath (b); g.setColour (juce::Colours::white.withAlpha (0.5f)); g.fillEllipse (Rect (r.getWidth() * 0.16f, r.getHeight() * 0.2f).withCentre ({ r.getX() + r.getWidth() * 0.28f, r.getY() + r.getHeight() * 0.28f })); Path t; t.addTriangle (knot.x, knot.y - 3, knot.x - 7, knot.y + 7, knot.x + 7, knot.y + 7); fill (g, t, mix (scr::green, scr::red, 0.3f));
        Path d; const float dash[] = { 4.0f, 4.0f }; juce::PathStrokeType (1.4f).createDashedStroke (d, shape (in).first, dash, 2); fill (g, d, scr::text.withAlpha (0.8f));
        const Rect bar (a.getX() + 18.0f, a.getBottom() - 32.0f, a.getWidth() - 36.0f, 8.0f); g.setColour (scr::panelEdge); g.fillRoundedRectangle (bar, 4.0f); g.setColour (f.outPeak > -0.3f ? scr::red : serB); g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * ramp (f.ago (0.0f).out, -48.0f, 0.0f)), 4.0f); words (g, signedDb (f.live ? f.outRms - f.inRms : 0.0f) + " LOUDER", Rect (150, 14).withCentre ({ a.getCentreX(), a.getBottom() - 12.0f }), 11.0f, scr::text);
    }
};
} // namespace xazaui
