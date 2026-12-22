// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Windows light up with the output spectrum; the neon sign on the roof of each enhanced band shines with its amount.
#pragma once
#include "XazaVisual.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 150, "CITY AT NIGHT: EACH TOWER IS A REGION, NEON = THE FIVE ENHANCED BANDS" };

struct Scene
{
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        const int n = 24; const float w = a.getWidth() / (float) n, base = a.getBottom() + 2.0f; juce::Random rnd (38); for (int i = 0; i < 60; ++i) dot (g, { a.getX() + rnd.nextFloat() * a.getWidth(), a.getY() + 14.0f + rnd.nextFloat() * a.getHeight() * 0.5f }, 0.5f + 0.7f * rnd.nextFloat(), scr::text.withAlpha (0.35f)); float roof[24];
        for (int i = 0; i < n; ++i)
        {
            const float h = a.getHeight() * (0.34f + 0.34f * rnd.nextFloat()), x = a.getX() + w * (float) i, v = Frame::at (f.out, 47.0f * ((float) i + 0.5f) / (float) n); roof[i] = base - h; g.setColour (mix (scr::background, scr::green, 0.10f + 0.05f * (float) (i % 3))); g.fillRect (x + 1.0f, base - h, w - 2.0f, h); const int rows = (int) (h / 9.0f), cols = 4; const int lit = juce::roundToInt (v * (float) rows * 1.25f);
            for (int r = 0; r < rows; ++r) for (int c = 0; c < cols; ++c) { const bool on = r < lit && rnd.nextFloat() < 0.86f; g.setColour (on ? mix (serB, scr::green, rnd.nextFloat() * 0.6f) : scr::text.withAlpha (0.05f)); g.fillRect (x + 5.0f + (w - 10.0f) * (float) c / (float) cols, base - 7.0f - 9.0f * (float) r, (w - 10.0f) / (float) cols - 2.0f, 4.6f); }
        }
        const auto q = p.readParams(); for (int k = 0; k < 5; ++k) { const float amount = (float) q.gainDb[(size_t) k], b = Frame::bandAt ((float) q.freqHz[(size_t) k]) / 47.0f, on = ramp (amount, 0.0f, 10.0f) * (0.45f + 0.55f * Frame::at (f.out, b * 47.0f)); const int i = juce::jlimit (0, n - 1, (int) (b * (float) n)); const Pt c (a.getX() + w * ((float) i + 0.5f), roof[i] - 18.0f); const auto col = hue (k); line (g, { c.x, roof[i] }, { c.x, c.y + 11.0f }, 1.6f, scr::dim); glow (g, c, 44.0f, col.withAlpha (0.55f * on)); ring (g, c, 11.0f, 3.4f, col.withAlpha (0.18f + 0.82f * on)); words (g, juce::String (k + 1), disc (c, 9.0f), 12.0f, mix (scr::dim, juce::Colours::white, on)); }
    }
};
} // namespace xazaui
