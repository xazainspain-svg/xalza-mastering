// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Perspective hall. The next arches are lit by the past level of the voice and darken at the speed of the decay.
#pragma once
#include "XazaVisual.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 130, "HALL: EACH ARCH IS A MOMENT LATER, LIT BY WHAT WAS SAID THEN" };

struct Scene
{
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        const auto s = p.settings(); const int n = 15; const Pt vp (a.getCentreX(), a.getY() + a.getHeight() * 0.60f); const float W = a.getWidth() * 0.5f, H = a.getHeight() * 0.62f; const Graphics::ScopedSaveState st (g); g.reduceClipRegion (a.expanded (6.0f).toNearestInt());
        for (int k = n; k >= 0; --k) { const float z = 1.0f / (1.0f + 0.30f * (float) k * (0.7f + 0.3f * s.size)), t = s.predelayMs * 0.001f + 0.10f * (float) k * s.size, lev = f.ago (t).out - 60.0f * t / juce::jmax (0.2f, s.decaySec), v = ramp (lev, -60.0f, -3.0f), w = W * z, h = H * z * 0.80f, base = vp.y + (a.getBottom() - vp.y + 8.0f) * z; const auto col = mix (mix (scr::background, scr::green, 0.10f), mix (serA, scr::green, (float) k / (float) n), v); const float th = 20.0f * z; Path q; q.startNewSubPath (vp.x - w, base); q.lineTo (vp.x - w, vp.y - h * 0.30f); q.cubicTo (vp.x - w, vp.y - h * 1.05f, vp.x + w, vp.y - h * 1.05f, vp.x + w, vp.y - h * 0.30f); q.lineTo (vp.x + w, base); ink (g, q, th, col); Path fl; const float z2 = 1.0f / (1.0f + 0.30f * (float) (k + 1) * (0.7f + 0.3f * s.size)); fl.addQuadrilateral (vp.x - w, base, vp.x + w, base, vp.x + W * z2, vp.y + (a.getBottom() - vp.y + 8.0f) * z2, vp.x - W * z2, vp.y + (a.getBottom() - vp.y + 8.0f) * z2); fill (g, fl, col.withAlpha (k % 2 ? 0.30f : 0.18f)); }
        glow (g, vp, 26.0f, serA.withAlpha (0.5f * ramp (p.wetLevelDb(), -48.0f, 0.0f))); g.setColour (scr::background.withAlpha (0.75f)); g.fillRoundedRectangle (a.getRight() - 168.0f, a.getBottom() - 18.0f, 164.0f, 16.0f, 4.0f); words (g, "GONE IN " + juce::String (s.decaySec, 1) + " s", Rect (a.getRight() - 164.0f, a.getBottom() - 17.0f, 156.0f, 14.0f), 12.0f, scr::text, juce::Justification::centredRight);
    }
};
} // namespace xazaui
