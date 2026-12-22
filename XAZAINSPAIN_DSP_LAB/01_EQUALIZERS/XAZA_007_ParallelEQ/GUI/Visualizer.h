// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Dry signal plus four bands in parallel; the width of a stream is what it contributes, the dashed ones subtract.
#pragma once
#include "XazaVisual.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 160, "FIVE STREAMS RUN SIDE BY SIDE AND MEET AT THE OUTPUT" };

struct Scene
{
    float phase = 0.0f;
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        phase += f.dt * (0.5f + 2.0f * f.level()); const float cy = a.getCentreY() + 5.0f, x0 = a.getX(), w = a.getWidth(); float total = 0.0f;
        for (int k = 0; k < 5; ++k)
        {
            float part = 0.55f, lev = f.inLevel(); bool minus = false;
            if (k > 0)
            {
                const auto id = "b" + juce::String (k); const float gain = value (p, id + "On") > 0.5f ? value (p, id + "Gain") : 0.0f;
                part = juce::jmin (1.6f, std::abs (std::pow (10.0f, std::abs (gain) / 20.0f) - 1.0f)); minus = gain < 0.0f; lev = Frame::at (f.in, Frame::bandAt (value (p, id + "Freq")));
            }
            const int lane = (k * 2) % 5; const float y = a.getY() + 20.0f + (a.getHeight() - 30.0f) * ((float) lane + 0.5f) / 5.0f, t = 1.5f + 15.0f * part * lev; total += minus ? -t : t; const auto col = hue (k);
            auto s = trace (64, [&] (int i) { const float u = (float) i / 63.0f, m = juce::jlimit (0.0f, 1.0f, std::min (u / 0.22f, (0.86f - u) / 0.24f)), e = m * m * (3 - 2 * m); return Pt (x0 + w * u, cy + (y - cy) * e + 2.5f * lev * std::sin (u * 26.0f - phase * 5.0f + (float) k)); });
            if (minus) { Path d; const float dash[] = { 7.0f, 6.0f }; juce::PathStrokeType (t).createDashedStroke (d, s, dash, 2); fill (g, d, col.withAlpha (0.75f)); } else ink (g, s, t, col.withAlpha (0.75f));
            for (int i = 0; i < 9; ++i) { const float u = std::fmod ((float) i / 9.0f + phase * 0.12f, 1.0f), m = juce::jlimit (0.0f, 1.0f, std::min (u / 0.22f, (0.86f - u) / 0.24f)), e = m * m * (3 - 2 * m); if (f.live) dot (g, { x0 + w * u, cy + (y - cy) * e }, 1.8f, scr::text.withAlpha (0.8f)); }
        }
        g.setColour (scr::text.withAlpha (0.85f)); g.fillRoundedRectangle (a.getRight() - 16.0f, cy - juce::jmax (3.0f, total * 0.5f), 8.0f, juce::jmax (6.0f, total), 3.0f);
    }
};
} // namespace xazaui
