// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Three shapes compose the poster. Each leaves copies to the right that last as long as the decay of its band.
#pragma once
#include "XazaVisual.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 120, "CIRCLE = LOW, SQUARE = MID, TRIANGLE = HIGH; THEIR COPIES ARE THE TAIL" };

struct Scene
{
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        const auto s = p.settings(); const float lim[] = { 25.0f, s.lowFreq, s.highFreq, 20000.0f }, d[] = { s.decay * s.lowMul, s.decay * s.midMul, s.decay * s.highMul }; const float cy = a.getCentreY() + 8.0f, R = a.getHeight() * 0.36f, W = a.getWidth() / 3.0f; const Colour col[] = { scr::red, serA, serB };
        for (int k = 0; k < 3; ++k) { const float x0 = a.getX() + W * (float) k + R + 8.0f, room = W - 2.2f * R - 14.0f; for (int c = 9; c >= 0; --c) { const float t = 0.12f * (float) c, v = Frame::mean (f.fall[(size_t) juce::jmin (Frame::fallN - 1, c * 2)], lim[k], lim[k + 1]) * std::exp (-6.9f * t / juce::jmax (0.2f, d[k]) * 0.35f), r = R * (0.30f + 0.70f * v); const Pt q (x0 + room * (float) c / 9.0f * (0.35f + 0.65f * s.space), cy); Path sh; if (k == 0) sh.addEllipse (disc (q, r)); else if (k == 1) sh.addRectangle (Rect (1.8f * r, 1.8f * r).withCentre (q)); else sh.addTriangle (q.x, q.y - r, q.x + r, q.y + r * 0.85f, q.x - r, q.y + r * 0.85f); if (c == 0) { fill (g, sh, col[k]); } else ink (g, sh, 1.8f, col[k].withAlpha (juce::jlimit (0.10f, 1.0f, v * 1.4f - 0.06f * (float) c))); } line (g, { a.getX() + W * (float) k + 6.0f, a.getBottom() - 3.0f }, { a.getX() + W * (float) k + 6.0f + (W - 16.0f) * unit (d[k] / 10.0f), a.getBottom() - 3.0f }, 4.0f, col[k]); words (g, juce::String (d[k], 1) + " s", Rect (a.getX() + W * (float) (k + 1) - 70.0f, a.getBottom() - 20.0f, 60.0f, 14.0f), 12.0f, scr::text, juce::Justification::centredRight); }
    }
};
} // namespace xazaui
