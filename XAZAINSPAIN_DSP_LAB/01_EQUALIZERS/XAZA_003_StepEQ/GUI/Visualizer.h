// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Everything goes in steps: one column of beads per third octave on a tilted board.
#pragma once
#include "Xaza3D.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Top, 150, "PEGBOARD: SOLID = OUTPUT, GLASS = TAKEN AWAY, SECOND COLOUR = ADDED" };

struct Scene
{
    World w;
    void draw (Graphics& g, Rect a, const Frame& f, auto&)
    {
        const int cols = 32, rows = 9; w.begin (a, f, { .pitch = 0.42f, .yaw = 0.0f, .sway = 0.05f }); const float dx = 1.86f * w.ax / (float) cols, dy = 1.62f / (float) rows, r = 0.082f;
        w.ground (-0.92f, mix (scr::panel, scr::text, 0.10f)); w.set (mix (scr::panel, scr::text, 0.16f), 0.3f); w.push(); w.move ({ 0, -0.06f, 0 }); w.rotX (-0.22f); w.box ({ 0, 0, -0.16f }, { w.ax * 0.95f, 0.88f, 0.10f }, 0.05f);
        for (int c = 0; c < cols; ++c)
        {
            const float b = (float) c * 47.0f / (float) (cols - 1); const int in = juce::roundToInt (Frame::at (f.in, b) * rows), out = juce::roundToInt (Frame::at (f.out, b) * rows);
            for (int k = 0; k < rows; ++k)
            {
                const V q { dx * ((float) c - 15.5f), dy * ((float) k - 4.0f), 0.0f };
                if (k < out) { w.set (k < in ? scr::green : serB, 0.8f); w.ball (q, r); } else if (k < in) { w.set (scr::red.withAlpha (0.35f), 0.8f); w.ball (q, r); } else { w.set (scr::background, 0.1f); w.plate (q - V { 0, 0, 0.055f }, { 0, 0, 1 }, r * 0.42f, 8); }
            }
        }
        w.pop(); w.end (g);
    }
};
} // namespace xazaui
