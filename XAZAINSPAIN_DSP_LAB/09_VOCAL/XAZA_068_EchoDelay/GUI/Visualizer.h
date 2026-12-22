// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// The scale is seconds. Left channel above the line, right below; each echo glows when it is actually heard.
#pragma once
#include "XazaVisual.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Top, 120, "REPEATED SUNS: ONE FOR EVERY ECHO, AT ITS REAL DISTANCE IN TIME" };

struct Scene
{
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        const auto s = p.settings(); const float tl = s.timeMsL * 0.001f, tr = (int) s.mode == 0 ? tl : juce::jmax (0.001f, s.timeMsR * 0.001f), span = juce::jlimit (0.25f, 16.0f, juce::jmax (tl, tr) * 6.5f), y = a.getCentreY() + 7.0f, x0 = a.getX() + 34.0f, W = a.getWidth() - 60.0f; line (g, { a.getX(), y }, { a.getRight(), y }, 1.4f, scr::dim); const float step = span > 6.0f ? 1.0f : span > 1.5f ? 0.25f : 0.05f; for (float t = 0.0f; t <= span + 0.001f; t += step) line (g, { x0 + W * t / span, y - 3.0f }, { x0 + W * t / span, y + 3.0f }, 1.0f, scr::dim); const float Rm = a.getHeight() * 0.36f;
        for (int side = 0; side < 2; ++side) { const float t0 = side == 0 ? tl : tr; for (int k = 9; k >= 0; --k) { const float t = t0 * (float) k; if (t > span * 1.02f) continue; const float keep = k == 0 ? 1.0f : std::pow (juce::jlimit (0.05f, 1.0f, s.feedback), 0.55f * (float) (k - 1)), v = ramp (f.ago (t).in, -44.0f, -3.0f) * keep, R = 5.0f + Rm * keep * (0.35f + 0.65f * v); const Pt c (x0 + W * t / span, y); const auto col = k == 0 ? scr::text : mix (serA, scr::red, (float) k / 9.0f); const Graphics::ScopedSaveState st (g); g.reduceClipRegion (Rect (a.getX() - 6.0f, side == 0 ? a.getY() : y + 1.5f, a.getWidth() + 12.0f, side == 0 ? y - a.getY() - 1.5f : a.getBottom() - y + 4.0f).toNearestInt()); glow (g, c, R * 1.7f, col.withAlpha (0.35f * v)); dot (g, c, R, col.withAlpha (0.20f + 0.80f * v)); for (int m = 1; m < 5; ++m) { g.setColour (scr::background.withAlpha (0.7f)); g.fillRect (c.x - R, y + (side == 0 ? -1.0f : 1.0f) * R * (float) m * 0.2f, 2 * R, 0.6f + 0.5f * (float) m); } } }
    }
};
} // namespace xazaui
