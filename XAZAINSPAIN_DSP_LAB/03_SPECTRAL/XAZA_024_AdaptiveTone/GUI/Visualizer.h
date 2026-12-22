// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Chameleon: scales wake up with the level; body, presence and air change hue as the adaptive depth moves.
#pragma once
#include "XazaVisual.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 150, "SKIN OF SCALES: EACH COLUMN IS A BAND, THE COLOUR TURNS WITH THE CORRECTION" };

struct Scene
{
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        const float depth = unit (p.engine.depth.load()), r = 13.0f, dx = r * 1.62f, dy = r * 0.92f; const int nx = (int) (a.getWidth() / dx) + 2, ny = (int) (a.getHeight() / dy) + 2;
        Path s; s.startNewSubPath (-r * 0.8f, -r * 0.5f); s.quadraticTo (-r * 0.8f, r * 0.6f, 0.0f, r); s.quadraticTo (r * 0.8f, r * 0.6f, r * 0.8f, -r * 0.5f); s.closeSubPath(); const auto edge = scr::background.withAlpha (0.8f);
        for (int y = 0; y < ny; ++y) for (int x = 0; x < nx; ++x)
        {
            const Pt c (a.getX() + dx * ((float) x + (y % 2 ? 0.5f : 0.0f)), a.getY() + dy * (float) y); const float b = 47.0f * unit ((c.x - a.getX()) / a.getWidth()), v = Frame::at (f.out, b), t = juce::jlimit (-1.0f, 1.0f, Frame::at (f.gain, b) / 8.0f), rise = unit (v * 1.5f - (a.getBottom() - c.y) / a.getHeight() + 0.12f + 0.12f * std::sin (c.x * 0.03f + (float) f.time * 1.3f));
            const auto col = mix (mix (scr::green, serA, unit (0.5f + 0.5f * std::sin (b * 0.13f + 4.0f * depth))), t > 0 ? serB : serC, std::abs (t));
            g.setColour (edge); g.fillPath (s, juce::AffineTransform::translation (c.x, c.y + 1.4f)); g.setColour (mix (scr::panel, col, 0.10f + 0.85f * rise)); g.fillPath (s, juce::AffineTransform::translation (c));
        }
        const Pt e (a.getRight() - 54.0f, a.getCentreY()); dot (g, e, 34.0f, scr::background); ring (g, e, 34.0f, 2.0f, scr::green); ring (g, e, 27.0f, 1.0f, scr::green.withAlpha (0.5f)); const Pt q = e.translated (f.balance * 24.0f, 10.0f - 20.0f * f.level()); dot (g, q, 15.0f, serA); g.setColour (scr::background); g.fillEllipse (Rect (4.0f + 14.0f * (1.0f - depth), 24.0f).withCentre (q)); g.setColour (scr::panel); g.fillRect (e.x - 100.0f, a.getBottom() - 16.0f, 134.0f, 14.0f); words (g, "ADAPTED " + juce::String (juce::roundToInt (depth * 100)) + " %", Rect (130, 14).withCentre ({ a.getRight() - 82.0f, a.getBottom() - 9.0f }), 10.0f, scr::text);
    }
};
} // namespace xazaui
