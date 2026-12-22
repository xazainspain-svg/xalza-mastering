// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// High voltage between two electrodes: the number and the violence of the arcs follow the gain reduction of the instant.
#pragma once
#include "XazaVisual.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 130, "EVERY FAST REDUCTION JUMPS THE GAP" };

struct Scene
{
    juce::Random rnd { 16 }; float gr = 0.0f; int age = 0; std::vector<Path> arcs;
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        gr = juce::jmax (ramp (-p.meters().gainReductionDb.load(), 0.0f, 14.0f), gr - 2.2f * f.dt); const float y = a.getCentreY() + 5.0f, x0 = a.getX() + 46.0f, x1 = a.getRight() - 46.0f;
        if (++age % 2 == 0) { arcs.clear(); const int n = f.live ? juce::roundToInt (gr * 6.0f + (gr > 0.02f ? 0.6f : 0.0f)) : 0; for (int k = 0; k < n; ++k) { const float amp = 8.0f + (a.getHeight() * 0.42f) * gr * rnd.nextFloat(), sgn = rnd.nextBool() ? 1.0f : -1.0f; Path b; b.startNewSubPath (x0, y); for (int i = 1; i < 30; ++i) { const float u = (float) i / 30.0f; const Pt q (x0 + (x1 - x0) * u + (rnd.nextFloat() - 0.5f) * 14.0f, y + sgn * amp * std::sin (u * 3.14f) * 0.7f + (rnd.nextFloat() - 0.5f) * amp * 0.9f); b.lineTo (q); if (rnd.nextFloat() < 0.10f * gr + 0.02f) { b.lineTo (q.translated ((rnd.nextFloat() - 0.3f) * 40.0f, (rnd.nextFloat() - 0.5f) * 60.0f)); b.startNewSubPath (q); } } b.lineTo (x1, y); arcs.push_back (b); } }
        glow (g, { x0, y }, 30.0f + 60.0f * gr, scr::green.withAlpha (0.2f + 0.5f * gr)); glow (g, { x1, y }, 30.0f + 60.0f * gr, scr::green.withAlpha (0.2f + 0.5f * gr));
        for (const auto& b : arcs) { ink (g, b, 6.0f, scr::green.withAlpha (0.16f)); ink (g, b, 1.6f, mix (scr::green, juce::Colours::white, 0.6f)); }
        for (float x : { x0, x1 }) { const float d = x == x0 ? -1.0f : 1.0f; Path e; e.addTriangle (x, y, x + d * 24.0f, y - 11.0f, x + d * 24.0f, y + 11.0f); fill (g, e, scr::text); g.setColour (scr::text.withAlpha (0.7f)); g.fillRect (juce::jmin (x + d * 24.0f, x + d * 46.0f), y - 7.0f, 22.0f, 14.0f); }
    }
};
} // namespace xazaui
