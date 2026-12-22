// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// The glass fizzes only with what the exciter adds; the liquid level is the output, and bubbles burst into sparks at the surface.
#pragma once
#include "XazaVisual.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Right, 220, "CHAMPAGNE: SMALL BUBBLES ARE THE HIGH AIR, LARGE ONES THE MID AIR" };

struct Scene
{
    struct Bub { float x, y, r, v; }; std::vector<Bub> bubs; juce::Random rnd { 75 }; float due[2] {}, lev = 0.0f;
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        lev = ease (lev, 0.45f + 0.5f * f.level(), f.dt, 0.3f); const float mid = ramp (p.engine.midNow.load(), 0.0f, 12.0f), high = ramp (p.engine.highNow.load(), 0.0f, 12.0f), W = a.getWidth() * 0.27f, top = a.getY() + 58.0f, bot = a.getBottom() - 104.0f, cx = a.getCentreX(), H = bot - top; auto half = [&] (float y) { const float u = juce::jlimit (0.0f, 1.0f, (bot - y) / H); return W * std::pow (u, 0.34f) * (1.0f - 0.10f * u * u); }; Path glass; glass.startNewSubPath (cx - half (top), top); for (int i = 1; i <= 30; ++i) { const float y = top + H * (float) i / 30.0f; glass.lineTo (cx - half (y), y); } for (int i = 30; i >= 0; --i) { const float y = top + H * (float) i / 30.0f; glass.lineTo (cx + half (y), y); }
        const float sy = bot - H * 0.92f * lev; { const Graphics::ScopedSaveState st (g); g.reduceClipRegion (glass); g.setGradientFill (juce::ColourGradient (mix (serA, scr::text, 0.25f).withAlpha (0.75f), cx, sy, mix (serA, scr::red, 0.25f).withAlpha (0.75f), cx, bot, false)); g.fillRect (cx - W * 1.2f, sy, 2.4f * W, bot - sy); g.setColour (juce::Colours::white.withAlpha (0.55f)); g.fillEllipse (Rect (2.0f * half (sy), 7.0f).withCentre ({ cx, sy })); }
        const float am[] = { mid, high }; for (int k = 0; k < 2; ++k) { due[k] += f.live ? am[k] * f.dt * (k == 0 ? 26.0f : 90.0f) * (0.3f + f.level()) : 0.0f; while (due[k] > 1.0f) { due[k] -= 1.0f; if (bubs.size() < 400) bubs.push_back ({ rnd.nextFloat() * 2.0f - 1.0f, bot - 6.0f, k == 0 ? 3.0f + 3.0f * rnd.nextFloat() : 0.9f + 1.2f * rnd.nextFloat(), 50.0f + 60.0f * rnd.nextFloat() }); } }
        for (auto& b : bubs) { b.y -= b.v * f.dt; b.v += 70.0f * f.dt; const float x = cx + b.x * 0.9f * half (juce::jmax (b.y, top)) + 2.0f * std::sin (b.y * 0.12f + b.x * 9.0f); if (b.y > sy) { ring (g, { x, b.y }, b.r, 1.2f, juce::Colours::white.withAlpha (0.9f)); } else { const float t = (sy - b.y) / 60.0f; dot (g, { x, b.y }, b.r * 0.45f * (1.0f - t) + 0.4f, scr::green.withAlpha (juce::jlimit (0.0f, 1.0f, 1.0f - t))); } } std::erase_if (bubs, [&] (const Bub& b) { return b.y < sy - 60.0f; });
        ink (g, glass, 2.0f, scr::text.withAlpha (0.85f)); g.setColour (scr::text.withAlpha (0.85f)); g.fillRect (cx - 2.0f, bot, 4.0f, 62.0f); g.fillEllipse (Rect (W * 1.7f, 9.0f).withCentre ({ cx, bot + 64.0f })); words (g, "MID " + juce::String (p.engine.midNow.load(), 1) + "   HIGH " + juce::String (p.engine.highNow.load(), 1), Rect (a.getWidth(), 14).withCentre ({ cx, a.getBottom() - 14.0f }), 12.0f, scr::text);
    }
};
} // namespace xazaui
