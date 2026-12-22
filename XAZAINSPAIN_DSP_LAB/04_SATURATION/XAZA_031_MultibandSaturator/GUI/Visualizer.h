// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Embers: flame height = level entering the saturator of the band, whiteness = what the plug-in adds there.
#pragma once
#include "XazaVisual.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 160, "ONE FIRE PER BAND: THE DRIVE FEEDS THE FLAMES" };

struct Scene
{
    float h[4] {};
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        const int n = juce::jlimit (2, 4, (int) p.readParams().numBands); const float w = a.getWidth() / (float) n, base = a.getBottom() - 8.0f, hot = ramp (f.addDb, -60.0f, -18.0f);
        for (int k = 0; k < n; ++k)
        {
            h[k] = ease (h[k], ramp (p.meters().drivePeakDb[(size_t) k].load(), -46.0f, 8.0f), f.dt, 0.06f); const float cx = a.getX() + w * ((float) k + 0.5f), H = (a.getHeight() - 26.0f) * h[k]; const float t = (float) f.time; glow (g, { cx, base }, w * (0.25f + 0.4f * h[k]), scr::red.withAlpha (0.45f * h[k]));
            for (int layer = 0; layer < 4; ++layer) { const float q = 1.0f - 0.23f * (float) layer, ww = juce::jmin (w * 0.42f, 105.0f) * q; Path fl; fl.startNewSubPath (cx - ww, base); const int tongues = 7; for (int i = 0; i < tongues; ++i) { const float u = ((float) i + 0.5f) / (float) tongues, bell = std::pow (std::sin (u * 3.14159f), 0.8f), flick = 0.68f + 0.32f * std::sin (t * (9.0f + (float) i * 1.7f) + (float) (i * 5 + k * 3 + layer)), x = cx - ww + 2 * ww * u, y = base - H * q * bell * flick; fl.quadraticTo (x - ww * 0.12f, y + H * 0.24f * q, x + 5.0f * std::sin (t * 6.0f + (float) i), y); fl.quadraticTo (x + ww * 0.06f, y + H * 0.3f * q, cx - ww + 2 * ww * (float) (i + 1) / (float) tongues, base - H * 0.18f * q * (i + 1 < tongues ? 1.0f : 0.0f)); } fl.closeSubPath(); fill (g, fl, mix (mix (scr::red, serA, (float) layer / 3.0f), juce::Colours::white, layer == 3 ? 0.25f + 0.7f * hot : 0.0f).withAlpha (0.85f)); }
            for (int i = 0; i < 9; ++i) dot (g, { cx + (float) (i - 4) * juce::jmin (w * 0.09f, 23.0f), base + 2.0f }, 7.0f, mix (scr::panelEdge, scr::red, unit (h[k] * 1.4f * (0.7f + 0.3f * std::sin (t * 3.0f + (float) i))))); for (int i = 0; i < 8; ++i) { const float u = std::fmod (t * (0.4f + 0.06f * (float) i) + (float) i * 0.37f, 1.0f); dot (g, { cx + 40.0f * std::sin ((float) i * 2.1f + u * 3.0f), base - u * (a.getHeight() - 12.0f) }, 1.7f, serA.withAlpha (h[k] * (1.0f - u))); }
        }
    }
};
} // namespace xazaui
