// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Bar code of the output, sample by sample, with no smoothing at all: width = level, full height = clipped.
#pragma once
#include "XazaVisual.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 130, "ZERO OR ONE: BLACK BARS ARE THE WAVE, SOLID BLOCKS ARE CLIPPED SAMPLES" };

struct Scene
{
    void draw (Graphics& g, Rect a, const Frame& f, auto&)
    {
        const int n = 128; const float w = a.getWidth() / (float) n, top = a.getY() + 18.0f, h = a.getHeight() - 32.0f; int clipped = 0;
        for (int i = 0; i < n; ++i) { const float in = f.inL[(size_t) (i * 3)], out = f.outL[(size_t) (i * 3)], v = std::sqrt (unit (std::abs (out))); const bool clip = std::abs (out) > 0.02f && std::abs (in) > std::abs (out) * 1.03f + 0.003f; clipped += clip; g.setColour (clip ? scr::red : scr::text); g.fillRect (std::floor (a.getX() + w * (float) i), top, juce::jmax (1.0f, std::round (w * v)), clip ? h : h * 0.86f); g.setColour (scr::text); g.fillRect (std::floor (a.getX() + w * (float) i), a.getBottom() - 9.0f, w * 0.7f, out > 0 ? 6.0f : 1.0f); }
        words (g, juce::String (clipped).paddedLeft ('0', 3) + " / 128", Rect (a.getRight() - 90.0f, a.getY() + 1.0f, 86.0f, 13.0f), 12.0f, clipped > 0 ? scr::red : scr::text, juce::Justification::centredRight);
    }
};
} // namespace xazaui
