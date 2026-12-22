// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// The input wave enters as white light. Each refracted beam opens with the width set for its band and shines with its level.
#pragma once
#include "XazaVisual.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 180, "PRISM: ONE BEAM IN, FOUR BANDS OUT, EACH AS WIDE AS IT SOUNDS" };

struct Scene
{
    float w[4] {}, v[4] {};
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        const float lim[] = { 25.0f, value (p, "f1"), value (p, "f2"), value (p, "f3"), 20000.0f }; const Pt c (a.getX() + a.getWidth() * 0.34f, a.getCentreY() + 8.0f); const float R = a.getHeight() * 0.42f; const Pt A (c.x, c.y - R), B (c.x + R * 0.95f, c.y + R * 0.72f), C (c.x - R * 0.95f, c.y + R * 0.72f), in (c.x - R * 0.47f, c.y - R * 0.10f), out (c.x + R * 0.47f, c.y - R * 0.06f);
        ink (g, trace (200, [&] (int i) { const float u = (float) i / 199.0f; return Pt (a.getX() + (in.x - a.getX()) * u, a.getBottom() - 34.0f + (in.y - a.getBottom() + 34.0f) * u + 13.0f * juce::jlimit (-1.0f, 1.0f, f.inL[(size_t) (i * 2)] * 2.0f) * (1.0f - u * u)); }), 2.6f, juce::Colours::white);
        for (int k = 0; k < 4; ++k) { const float width = p.state.getParameter ("w" + juce::String (k + 1)) != nullptr ? value (p, "w" + juce::String (k + 1)) : 1.0f, unitW = width > 4.0f ? width * 0.01f : width; w[k] = ease (w[k], unitW, f.dt, 0.15f); v[k] = ease (v[k], Frame::mean (f.out, lim[k], lim[k + 1]), f.dt, 0.08f); const float y = a.getY() + 28.0f + (a.getHeight() - 44.0f) * ((float) k + 0.5f) / 4.0f, open = 3.0f + 17.0f * juce::jmin (2.0f, w[k]) * 0.5f; Path b; b.addTriangle (out.x - R * 0.1f, out.y + 0.12f * R * (float) k, a.getRight() + 6.0f, y - open, a.getRight() + 6.0f, y + open); g.setGradientFill (juce::ColourGradient (hue (k).withAlpha (0.95f), out.x, out.y, hue (k).withAlpha (0.25f + 0.7f * v[k]), a.getRight(), y, false)); g.fillPath (b); line (g, in, { out.x - R * 0.1f, out.y + 0.12f * R * (float) k }, 1.5f + 2.0f * v[k], hue (k).withAlpha (0.6f)); words (g, juce::String (juce::roundToInt (100.0f * w[k])) + " %", Rect (60, 14).withCentre ({ a.getRight() - 34.0f, y }), 12.0f, scr::text); }
        Path t; t.addTriangle (A, B, C); fill (g, t, juce::Colours::white.withAlpha (0.08f)); ink (g, t, 2.2f, scr::text);
    }
};
} // namespace xazaui
