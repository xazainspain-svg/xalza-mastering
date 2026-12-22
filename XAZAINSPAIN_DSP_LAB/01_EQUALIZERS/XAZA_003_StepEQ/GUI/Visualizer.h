// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Everything goes in steps: one column of pegs per third octave, one peg every 3 dB.
#pragma once
#include "XazaVisual.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Top, 150, "PEGBOARD: LIT = OUTPUT, OUTLINED = TAKEN AWAY, SECOND COLOUR = ADDED" };

struct Scene
{
    void draw (Graphics& g, Rect a, const Frame& f, auto&)
    {
        const int cols = 32, rows = 16; a.removeFromTop (12.0f); const float dx = a.getWidth() / (float) cols, dy = a.getHeight() / (float) rows, r = juce::jmin (dx, dy) * 0.36f;
        for (int c = 0; c < cols; ++c)
        {
            const float b = (float) c * 47.0f / (float) (cols - 1); const int in = juce::roundToInt (Frame::at (f.in, b) * rows), out = juce::roundToInt (Frame::at (f.out, b) * rows);
            for (int k = 0; k < rows; ++k)
            {
                const Pt q (a.getX() + dx * ((float) c + 0.5f), a.getBottom() - dy * ((float) k + 0.5f));
                if (k < out) dot (g, q, r, k < in ? scr::green : serB); else if (k < in) ring (g, q, r, 1.2f, scr::red); else dot (g, q, r * 0.36f, scr::panelEdge);
            }
        }
    }
};
} // namespace xazaui
