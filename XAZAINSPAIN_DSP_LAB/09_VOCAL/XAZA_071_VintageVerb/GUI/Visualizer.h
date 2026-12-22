// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Red dot matrix. New spectra enter at the top and sink; bass columns fade at the bass decay, the rest at the mid decay.
#pragma once
#include "XazaVisual.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Left, 220, "LED WALL: THE TAIL FALLS LINE BY LINE; FEWER BITS, FEWER STEPS" };

struct Scene
{
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        const auto s = p.settings(); const int nx = 16; const float d = a.getWidth() / (float) nx; const int ny = (int) ((a.getHeight() - 60.0f) / d); const float y0 = a.getY() + 34.0f; const int steps = (int) s.bits == 0 ? 16 : (int) s.bits == 1 ? 6 : 4; g.setColour (juce::Colour (0xff120304)); g.fillRoundedRectangle (a.getX() - 3.0f, y0 - 3.0f, a.getWidth() + 6.0f, d * (float) ny + 6.0f, 5.0f);
        for (int y = 0; y < ny; ++y) for (int x = 0; x < nx; ++x) { const int age = juce::jmin (Frame::fallN - 1, y); const float b = 47.0f * ((float) x + 0.5f) / (float) nx, dec = b < Frame::bandAt (s.crossover) ? s.bassDecay : s.midDecay; float v = Frame::at (f.fall[(size_t) age], b) * std::exp (-0.9f * (float) y * 0.10f / juce::jmax (0.2f, dec)); v = std::round (unit (v * 1.1f) * (float) steps) / (float) steps; const Pt c (a.getX() + d * ((float) x + 0.5f), y0 + d * ((float) y + 0.5f)); if (v > 0.75f) dot (g, c, d * 0.52f, juce::Colour (0xffff2a1e).withAlpha (0.25f)); dot (g, c, d * 0.34f, mix (juce::Colour (0xff3a0a0a), juce::Colour (0xffff4030), v)); }
        words (g, juce::String (s.midDecay, 1) + " s", Rect (a.getX() + 2.0f, a.getBottom() - 24.0f, 90.0f, 22.0f), 20.0f, juce::Colour (0xffff5a48), juce::Justification::centredLeft); words (g, "BASS " + juce::String (s.bassDecay, 1), Rect (a.getRight() - 100.0f, a.getBottom() - 22.0f, 98.0f, 18.0f), 13.0f, scr::dim, juce::Justification::centredRight);
    }
};
} // namespace xazaui
