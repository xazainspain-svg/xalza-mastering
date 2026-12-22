// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Layers of mist rise with the wet level; the stripes at different depths are lows, mids and highs, each clearing at its own speed.
#pragma once
#include "XazaVisual.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Left, 220, "FOG: THE DENSER THE REVERB, THE FEWER HILLS YOU SEE" };

struct Scene
{
    float band[3] {};
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        const auto s = p.settings(); const float d[] = { s.decaySec * s.lowMult, s.decaySec, s.decaySec * s.highMult }, lim[] = { 25.0f, 250.0f, 4000.0f, 20000.0f }; for (int k = 0; k < 3; ++k) { const float v = Frame::mean (f.out, lim[k], lim[k + 1]) * (0.45f + s.mix); band[k] = v > band[k] ? ease (band[k], v, f.dt, 0.15f) : ease (band[k], v, f.dt, juce::jlimit (0.1f, 4.0f, d[k] * 0.5f)); }
        const Graphics::ScopedSaveState st (g); g.reduceClipRegion (a.expanded (6.0f).toNearestInt()); g.setGradientFill (juce::ColourGradient (mix (scr::background, scr::green, 0.30f), 0, a.getY(), mix (scr::background, scr::text, 0.30f), 0, a.getBottom(), false)); g.fillRect (a.expanded (6.0f)); dot (g, { a.getX() + a.getWidth() * 0.66f, a.getY() + 110.0f }, 24.0f, mix (scr::text, serA, 0.3f).withAlpha (0.85f));
        const int hills = 6; for (int k = 0; k < hills; ++k) { const float u = (float) k / (float) (hills - 1), y = a.getY() + a.getHeight() * (0.30f + 0.62f * u); auto q = trace (56, [&] (int i) { const float x = (float) i / 55.0f; return Pt (a.getX() - 8.0f + (a.getWidth() + 16.0f) * x, y - 26.0f * std::sin (x * (3.0f + 1.7f * (float) k) + 2.1f * (float) k) - 11.0f * std::sin (x * (11.0f - (float) k) + (float) k)); }); q.lineTo (a.getRight() + 8.0f, a.getBottom() + 8.0f); q.lineTo (a.getX() - 8.0f, a.getBottom() + 8.0f); q.closeSubPath(); fill (g, q, mix (mix (scr::background, scr::green, 0.62f), mix (scr::background, juce::Colours::black, 0.35f), u)); const float b = band[2 - juce::jmin (2, k / 2)]; for (int m = 0; m < 4; ++m) { const float w = a.getWidth() * (0.8f + 0.3f * (float) m), x = a.getX() + std::fmod ((float) f.time * (5.0f + 3.0f * (float) (m + k)) + 97.0f * (float) (m * 3 + k), a.getWidth() + w) - w, h = 34.0f + 26.0f * b; const auto r = Rect (x, y + 14.0f - 9.0f * (float) m, w, h); juce::ColourGradient cg (scr::text.withAlpha (0.42f * b), r.getCentreX(), r.getCentreY(), scr::text.withAlpha (0.0f), r.getRight(), r.getCentreY(), true); g.setGradientFill (cg); g.fillEllipse (r); } }
        words (g, juce::String (s.decaySec, 1) + " s", Rect (a.getX() + 6.0f, a.getBottom() - 30.0f, 100.0f, 24.0f), 21.0f, scr::text, juce::Justification::centredLeft);
    }
};
} // namespace xazaui
