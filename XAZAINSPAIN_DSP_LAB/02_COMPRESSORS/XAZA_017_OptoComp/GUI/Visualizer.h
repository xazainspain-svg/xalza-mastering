// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Bulb and photocell: brighter bulb = more reduction; the cell below keeps the slow part of the release.
#pragma once
#include "XazaVisual.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Right, 230, "THE LAMP DRIVES THE CELL; THE CELL TURNS THE LEVEL DOWN" };

struct Scene
{
    float lamp = 0.0f, cell = 0.0f;
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        lamp = ease (lamp, ramp (-p.meters().gainReductionDb.load(), 0.0f, 12.0f), f.dt, 0.04f); cell = ease (cell, lamp, f.dt, lamp > cell ? 0.1f : 1.4f);
        const float r = juce::jmin (a.getWidth() * 0.25f, a.getHeight() * 0.13f); const Pt c (a.getCentreX(), a.getY() + a.getHeight() * 0.30f); const Rect eye = Rect (r * 2.6f, r * 0.72f).withCentre ({ c.x, a.getBottom() - 54.0f });
        Path beam; beam.startNewSubPath (c.x - r * 0.4f, c.y + r * 1.9f); beam.lineTo (c.x + r * 0.4f, c.y + r * 1.9f); beam.lineTo (eye.getRight(), eye.getCentreY()); beam.lineTo (eye.getX(), eye.getCentreY()); beam.closeSubPath(); g.setGradientFill (juce::ColourGradient (serA.withAlpha (0.55f * lamp), 0, c.y + r * 1.8f, serA.withAlpha (0.12f * lamp), 0, eye.getCentreY(), false)); g.fillPath (beam);
        glow (g, c, r * (1.6f + 1.6f * lamp), serA.withAlpha (0.10f + 0.6f * lamp)); Path b; b.startNewSubPath (c.x - r * 0.42f, c.y + r * 1.35f); b.cubicTo (c.x - r * 0.42f, c.y + r * 0.9f, c.x - r, c.y + r * 0.7f, c.x - r, c.y); b.addCentredArc (c.x, c.y, r, r, 0, -halfPi, halfPi); b.cubicTo (c.x + r, c.y + r * 0.7f, c.x + r * 0.42f, c.y + r * 0.9f, c.x + r * 0.42f, c.y + r * 1.35f); b.closeSubPath();
        fill (g, b, mix (scr::text.withAlpha (0.12f), serA.withAlpha (0.8f), lamp)); ink (g, b, 1.8f, scr::text.withAlpha (0.7f)); ink (g, trace (40, [&] (int i) { const float u = (float) i / 39.0f; return Pt (c.x + r * (u - 0.5f), c.y + r * 0.12f * std::sin (u * 38.0f)); }), 2.0f, mix (scr::red, juce::Colours::white, lamp)); for (float s : { -1.0f, 1.0f }) line (g, { c.x + s * r * 0.5f, c.y }, { c.x + s * r * 0.2f, c.y + r * 1.35f }, 1.2f, scr::text.withAlpha (0.6f));
        for (int k = 0; k < 4; ++k) { g.setColour (scr::text.withAlpha (k % 2 ? 0.35f : 0.6f)); g.fillRoundedRectangle (c.x - r * 0.44f, c.y + r * (1.38f + 0.13f * (float) k), r * 0.88f, r * 0.11f, 2.0f); }
        g.setColour (scr::panelEdge); g.fillEllipse (eye.expanded (6, 4)); g.setColour (mix (scr::background, scr::green, 0.15f + 0.8f * cell)); g.fillEllipse (eye); Path z; for (int k = 0; k < 7; ++k) { const float x = eye.getX() + eye.getWidth() * (0.14f + 0.12f * (float) k), h = eye.getHeight() * 0.3f; if (k == 0) z.startNewSubPath (x, eye.getCentreY() + h); z.lineTo (x, eye.getCentreY() + (k % 2 ? -h : h)); } ink (g, z, 2.0f, scr::background);
        words (g, "CELL " + juce::String (juce::roundToInt (cell * 100.0f)) + " %", Rect (120, 14).withCentre ({ c.x, a.getBottom() - 14.0f }), 11.0f, scr::dim);
    }
};
} // namespace xazaui
