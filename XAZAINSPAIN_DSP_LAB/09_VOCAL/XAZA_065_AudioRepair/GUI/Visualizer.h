// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Dust falls where the removed sound is, low notes left and high notes right; clicks and clipped peaks drop as chips.
#pragma once
#include "XazaVisual.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 130, "SWEPT AWAY: THE PILE IS WHAT WAS TAKEN OUT OF THE RECORDING" };

struct Scene
{
    struct Grain { float x, y, v, s; bool chip; }; std::vector<Grain> dust; float pile[96] {}; int seen = -1; juce::Random rnd { 65 };
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        const float floor = a.getBottom() - 6.0f, w = a.getWidth() / 96.0f; for (int i = 0; i < 48; ++i) if (f.live && rnd.nextFloat() < 0.9f * f.add[(size_t) i] * f.dt * 30.0f && dust.size() < 420) dust.push_back ({ a.getX() + a.getWidth() * ((float) i + rnd.nextFloat()) / 48.0f, a.getY() + 20.0f, 20.0f + 40.0f * rnd.nextFloat(), 1.0f + 1.4f * rnd.nextFloat(), false }); const int n = p.clicksFixed() + p.clipsFixed(); if (seen >= 0) for (int k = 0; k < juce::jmin (6, n - seen); ++k) dust.push_back ({ a.getX() + a.getWidth() * rnd.nextFloat(), a.getY() + 20.0f, 60.0f, 4.0f, true }); seen = n;
        for (auto& d : dust) { d.v += 190.0f * f.dt; d.y += d.v * f.dt; const int c = juce::jlimit (0, 95, (int) ((d.x - a.getX()) / w)); if (d.y > floor - pile[c]) { d.y = 1.0e6f; pile[c] += d.chip ? 5.0f : 1.2f; } } std::erase_if (dust, [] (const Grain& d) { return d.y > 1.0e5f; }); for (int i = 1; i < 95; ++i) { const float m = (pile[i - 1] + pile[i + 1]) * 0.5f; if (pile[i] > m + 1.5f) { const float t = (pile[i] - m) * 0.3f; pile[i] -= t; pile[i - 1] += t * 0.5f; pile[i + 1] += t * 0.5f; } } for (auto& v : pile) v = juce::jmin (v * (1.0f - 0.10f * f.dt), a.getHeight() * 0.55f);
        Path h; h.startNewSubPath (a.getX(), floor); for (int i = 0; i < 96; ++i) h.lineTo (a.getX() + w * ((float) i + 0.5f), floor - 2.0f - pile[i]); h.lineTo (a.getRight(), floor); h.closeSubPath(); fill (g, h, mix (scr::dim, serA, 0.35f)); for (const auto& d : dust) { g.setColour (d.chip ? scr::red : mix (scr::dim, scr::text, 0.5f)); if (d.chip) g.fillRect (d.x - 4.0f, d.y - 3.0f, 8.0f, 6.0f); else g.fillEllipse (disc ({ d.x, d.y }, d.s)); } g.setColour (scr::text); g.fillRect (a.getX(), floor, a.getWidth(), 2.0f);
        ink (g, trace (256, [&] (int i) { return Pt (a.getX() + a.getWidth() * (float) i / 255.0f, a.getY() + 30.0f - 11.0f * juce::jlimit (-1.0f, 1.0f, 2.0f * f.outL[(size_t) (i * 2)])); }), 1.6f, scr::green); words (g, juce::String (p.clicksFixed()) + " CLICKS  " + juce::String (p.clipsFixed()) + " PEAKS REPAIRED", Rect (a.getRight() - 300.0f, a.getY() + 1.0f, 296.0f, 13.0f), 12.0f, scr::text, juce::Justification::centredRight);
    }
};
} // namespace xazaui
