// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Coil springs under load, drawn to scale: 12 dB of gain reduction close the spring completely.
#pragma once
#include "XazaVisual.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 150, "ONE SPRING PER BAND: THE WEIGHT IS THE LEVEL, THE SHORTENING IS THE REDUCTION" };

struct Scene
{
    float gr[4] {}, lv[4] {};
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        const int n = juce::jlimit (2, 4, (int) p.readParams().numBands); const float w = a.getWidth() / (float) n, floor = a.getBottom() - 10.0f, H = a.getHeight() - 68.0f; g.setColour (scr::panelEdge); g.fillRect (a.getX(), floor, a.getWidth(), 4.0f);
        for (int k = 0; k < n; ++k)
        {
            gr[k] = ease (gr[k], -p.meters().grDb[(size_t) k].load(), f.dt, 0.05f); lv[k] = ease (lv[k], ramp (p.meters().levelDb[(size_t) k].load(), -54.0f, -6.0f), f.dt, 0.06f);
            const float x = a.getX() + w * ((float) k + 0.5f), h = H * (1.0f - 0.8f * ramp (gr[k], 0.0f, 12.0f)), r = juce::jmin (44.0f, w * 0.2f); const auto col = hue (k + 1); const int turns = 7;
            for (int s = 0; s < turns; ++s) { const float y0 = floor - h * (float) s / (float) turns, y1 = floor - h * ((float) s + 0.5f) / (float) turns, y2 = floor - h * (float) (s + 1) / (float) turns; line (g, { x - r, y1 }, { x + r, y2 }, 3.0f, mix (col, scr::background, 0.55f)); line (g, { x + r, y0 }, { x - r, y1 }, 5.0f, col); }
            const float m = 16.0f + 28.0f * lv[k], ww = r * (1.1f + 0.7f * lv[k]); Path wt; wt.addQuadrilateral (x - ww, floor - h, x + ww, floor - h, x + ww * 0.72f, floor - h - m, x - ww * 0.72f, floor - h - m); fill (g, wt, mix (scr::panelEdge, scr::text, 0.35f + 0.5f * lv[k])); g.setColour (col); g.fillRoundedRectangle (x - r - 6.0f, floor - h - 3.0f, 2 * r + 12.0f, 5.0f, 2.0f);
            for (int t = 0; t <= 4; ++t) { const float y = floor - H * (1.0f - 0.2f * (float) t); line (g, { x + r + 22.0f, y }, { x + r + 30.0f, y }, 1.0f, scr::dim); } dot (g, { x + r + 26.0f, floor - h }, 3.0f, scr::red); words (g, juce::String (-gr[k], 1) + " dB", Rect (60, 13).withCentre ({ x + r + 58.0f, floor - h }), 11.0f, scr::text);
        }
    }
};
} // namespace xazaui
