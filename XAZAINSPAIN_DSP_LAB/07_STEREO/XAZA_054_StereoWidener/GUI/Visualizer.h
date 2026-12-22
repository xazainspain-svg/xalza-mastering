// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Every direction of the stereo field is a ray of the sun; its length is the energy that comes from there. The water mirrors the mono sum.
#pragma once
#include "XazaVisual.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 180, "SUNSET PANORAMA: THE WIDER THE MIX, THE WIDER THE SKY" };

struct Scene
{
    float e[61] {}, wide = 0.0f;
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        float now[61] {}, top = 1.0e-4f; for (int i = 0; i < Frame::waveN; ++i) { const float m = f.outL[(size_t) i] + f.outR[(size_t) i], s = f.outR[(size_t) i] - f.outL[(size_t) i], n = std::sqrt (m * m + s * s); if (n < 0.002f) continue; const float an = std::atan2 (s, std::abs (m) + 1.0e-6f) * (m < 0 ? -1.0f : 1.0f); now[juce::jlimit (0, 60, juce::roundToInt (30.0f + 30.0f * an / halfPi))] += n * n; } for (auto& v : now) top = juce::jmax (top, v);
        const float hor = a.getBottom() - 46.0f; const Pt c (a.getCentreX(), hor); wide = ease (wide, 0.5f * (1.0f - f.corr), f.dt, 0.3f); g.setGradientFill (juce::ColourGradient (mix (scr::background, serC, 0.25f), 0, a.getY(), mix (scr::background, serA, 0.55f), 0, hor, false)); g.fillRect (a.expanded (6.0f).withBottom (hor));
        const float L = a.getHeight() - 74.0f; for (int i = 0; i < 61; ++i) { e[i] = ease (e[i], std::sqrt (now[i] / top) * (0.4f + 0.6f * f.level()), f.dt, 0.14f); const float an = halfPi * 0.98f * ((float) i - 30.0f) / 30.0f, sx = 1.0f + 2.2f * std::abs (std::sin (an)), d = 0.021f; auto P = [&] (float r, float t) { auto q = polar (c, r, t); return Pt (c.x + (q.x - c.x) * sx, q.y); }; Path ray; ray.addQuadrilateral (P (38.0f, an - d).x, P (38.0f, an - d).y, P (38.0f, an + d).x, P (38.0f, an + d).y, P (42.0f + L * e[i], an + d).x, P (42.0f + L * e[i], an + d).y, P (42.0f + L * e[i], an - d).x, P (42.0f + L * e[i], an - d).y); fill (g, ray, mix (serA, scr::green, std::abs ((float) i - 30.0f) / 30.0f).withAlpha (0.35f + 0.65f * e[i])); }
        { const Graphics::ScopedSaveState s (g); g.reduceClipRegion (a.expanded (6.0f).withBottom (hor).toNearestInt()); dot (g, c, 34.0f, serA); } g.setColour (mix (scr::background, scr::green, 0.22f)); g.fillRect (a.expanded (6.0f).withTop (hor)); for (int k = 0; k < 7; ++k) { const float y = hor + 5.0f + 6.0f * (float) k, w = (30.0f + 13.0f * (float) k) * (0.6f + 0.7f * f.level()) + 3.0f * std::sin ((float) f.time * 3.0f + (float) k); g.setColour (serA.withAlpha (0.8f - 0.09f * (float) k)); g.fillRoundedRectangle (c.x - w, y, 2 * w, 2.6f, 1.3f); }
        const float in = p.engine.inCorrelation.load(), out = p.engine.outCorrelation.load(); words (g, "CORRELATION " + juce::String (in, 2) + " > " + juce::String (out, 2), Rect (a.getRight() - 230.0f, a.getBottom() - 18.0f, 226.0f, 14.0f), 12.0f, out < 0 ? scr::red : scr::text, juce::Justification::centredRight); juce::ignoreUnused (wide);
    }
};
} // namespace xazaui
