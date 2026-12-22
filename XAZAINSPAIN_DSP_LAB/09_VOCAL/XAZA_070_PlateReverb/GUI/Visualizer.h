// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Chladni figure: the strongest region of the sound chooses the pattern; the sand jumps with the level and settles as the plate rings out.
#pragma once
#include "XazaVisual.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Right, 220, "SAND ON THE PLATE GATHERS WHERE THE STEEL STANDS STILL" };

struct Scene
{
    std::vector<Pt> sand; juce::Random rnd { 70 }; float n = 3.0f, m = 2.0f, ringOut = 0.0f;
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        const auto s = p.settings(); if (sand.empty()) for (int i = 0; i < 1500; ++i) sand.push_back ({ rnd.nextFloat(), rnd.nextFloat() }); int top = 8; for (int i = 4; i < 44; ++i) if (f.out[(size_t) i] > f.out[(size_t) top]) top = i; n = ease (n, (float) (2 + top / 8), f.dt, 0.6f); m = ease (m, (float) (1 + (top * 3 / 7) % 5) + 0.02f, f.dt, 0.6f); const float w = ramp (p.wetLevelDb(), -54.0f, -6.0f); ringOut = w > ringOut ? w : ease (ringOut, w, f.dt, juce::jmax (0.05f, s.decaySec * 0.4f));
        const float side = a.getWidth() - 34.0f, hh = juce::jmin (a.getHeight() - 110.0f, side * 2.3f); const Rect pl = Rect (side, hh).withCentre (a.getCentre().translated (0, 4.0f)); const float shake = 2.0f * ringOut * std::sin ((float) f.time * 60.0f); for (int k = 0; k < 4; ++k) { const Pt c (k % 2 ? pl.getRight() - 4.0f : pl.getX() + 4.0f, k < 2 ? pl.getY() : pl.getBottom()), e (c.x, k < 2 ? a.getY() + 20.0f : a.getBottom() - 4.0f); ink (g, trace (41, [&] (int i) { const float u = (float) i / 40.0f; return Pt (c.x + 5.0f * std::sin (u * tau * 5.0f), c.y + (e.y - c.y) * u + shake * (1.0f - u)); }), 1.8f, scr::dim); }
        const Rect q = pl.translated (0, shake); g.setGradientFill (juce::ColourGradient (mix (scr::panel, scr::text, 0.32f), q.getX(), q.getY(), mix (scr::panel, scr::text, 0.12f), q.getRight(), q.getBottom(), false)); g.fillRect (q); g.setColour (scr::text.withAlpha (0.7f)); g.drawRect (q, 2.0f); const float pi = tau * 0.5f; auto field = [&] (Pt c) { return std::cos (n * pi * c.x) * std::cos (m * pi * c.y * 1.6f) - std::cos (m * pi * c.x) * std::cos (n * pi * c.y * 1.6f); }; g.setColour (serA); for (auto& c : sand) { const float v = field (c), kick = (0.004f + 0.05f * ringOut) * juce::jmin (1.0f, std::abs (v)); Pt t (juce::jlimit (0.0f, 1.0f, c.x + kick * (rnd.nextFloat() * 2.0f - 1.0f)), juce::jlimit (0.0f, 1.0f, c.y + kick * (rnd.nextFloat() * 2.0f - 1.0f))); if (std::abs (field (t)) < std::abs (v) || rnd.nextFloat() < 0.10f * ringOut) c = t; g.fillRect (q.getX() + 3.0f + (q.getWidth() - 7.0f) * c.x, q.getY() + 3.0f + (q.getHeight() - 7.0f) * c.y, 1.5f, 1.5f); }
    }
};
} // namespace xazaui
