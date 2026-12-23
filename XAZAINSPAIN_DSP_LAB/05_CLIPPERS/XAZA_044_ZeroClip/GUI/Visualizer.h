// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Bar code in relief, sample by sample, with no smoothing at all: width and height = level, full height = clipped.
#pragma once
#include "Xaza3D.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 130, "ZERO OR ONE: TALL BLOCKS ARE THE WAVE, THE ONES THAT TOUCH THE TOP ARE CLIPPED" };

struct Scene
{
    World w;
    void draw (Graphics& g, Rect a, const Frame& f, auto&)
    {
        const int n = 128; int clipped = 0; w.begin (a, f, { .pitch = 0.42f, .yaw = 0.0f, .sway = 0.08f }); w.base (-0.80f, 0.0f); const float dx = 1.90f * w.ax / (float) n;
        for (int i = 0; i < n; ++i) { const float in = f.inL[(size_t) (i * 3)], out = f.outL[(size_t) (i * 3)], v = std::sqrt (unit (std::abs (out))); const bool clip = std::abs (out) > 0.02f && std::abs (in) > std::abs (out) * 1.03f + 0.003f; clipped += clip; const float x = dx * ((float) i - 63.5f), h = clip ? 0.72f : 0.06f + 0.52f * v; w.set (clip ? scr::red : scr::text, 0.15f, clip ? 0.25f : 0.0f); w.box ({ x, -0.80f + h, 0 }, { dx * juce::jmax (0.10f, 0.47f * v), h, 0.42f }); w.set (out > 0 ? scr::text : mix (scr::panel, scr::text, 0.25f), 0.1f); w.box ({ x, -0.77f, 0.72f }, { dx * 0.36f, 0.03f, 0.08f }); }
        w.end (g); words (g, juce::String (clipped).paddedLeft ('0', 3) + " / 128", Rect (a.getRight() - 90.0f, a.getY() + 1.0f, 86.0f, 13.0f), 12.0f, clipped > 0 ? scr::red : scr::text, juce::Justification::centredRight);
    }
};
} // namespace xazaui
