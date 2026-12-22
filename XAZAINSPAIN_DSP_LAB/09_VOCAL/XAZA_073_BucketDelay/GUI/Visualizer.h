// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Sixteen buckets share the delay time between them. The water in each one is the level the sound had when it entered; spilling feeds the first again.
#pragma once
#include "XazaVisual.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 130, "BUCKET BRIGADE: EVERY BUCKET HANDS ITS WATER TO THE NEXT" };

struct Scene
{
    double beat = 0.0;
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        const auto s = p.settings(); const int n = 16; const float w = (a.getWidth() - 40.0f) / (float) n, T = s.timeMsL * 0.001f, base = a.getBottom() - 12.0f, bh = a.getHeight() * 0.44f; beat += f.dt * juce::jlimit (0.5, 6.0, (double) n / juce::jmax (0.05, (double) T) * 0.12); const float ph = (float) (beat - std::floor (beat)); const bool odd = ((int) beat) & 1;
        for (int k = 0; k < n; ++k) { const float t = T * ((float) k + 1.0f) / (float) n, v = juce::jmax (ramp (f.ago (t).in, -44.0f, -3.0f), s.feedback * ramp (f.ago (t + T).in, -44.0f, -3.0f)), cx = a.getX() + 20.0f + w * ((float) k + 0.5f), tip = ((k & 1) == (odd ? 1 : 0)) ? std::sin (ph * tau * 0.5f) : 0.0f, lift = 13.0f * tip; { const Graphics::ScopedSaveState st (g); g.addTransform (juce::AffineTransform::rotation (0.42f * tip, cx, base - lift - bh * 0.5f)); const float W0 = w * 0.30f, W1 = w * 0.40f, y1 = base - lift, y0 = y1 - bh; Path b; b.addQuadrilateral (cx - W1, y0, cx + W1, y0, cx + W0, y1, cx - W0, y1); fill (g, b, scr::panel); if (v > 0.02f) { const float fy = y1 - (bh - 4.0f) * v, fw = W0 + (W1 - W0) * v; Path q; q.addQuadrilateral (cx - fw + 2, fy, cx + fw - 2, fy, cx + W0 - 2, y1 - 2, cx - W0 + 2, y1 - 2); fill (g, q, mix (serB, scr::green, (float) k / (float) n)); } ink (g, b, 1.8f, scr::text.withAlpha (0.8f)); Path h; h.addCentredArc (cx, y0, W1, 12.0f, 0, -halfPi, halfPi, true); ink (g, h, 1.5f, scr::dim); } if (tip > 0.25f && v > 0.05f && k < n - 1) { Path j; j.startNewSubPath (cx + w * 0.36f, base - lift - bh * 0.92f); j.quadraticTo (cx + w * 0.75f, base - lift - bh * 1.05f, cx + w * 0.95f, base - bh * 0.6f); ink (g, j, 1.0f + 4.0f * v * tip, mix (serB, scr::green, (float) k / (float) n)); } }
        g.setColour (scr::text.withAlpha (0.5f)); g.fillRect (a.getX() + 8.0f, base + 2.0f, a.getWidth() - 16.0f, 2.0f); words (g, juce::String (juce::roundToInt (s.timeMsL)) + " ms", Rect (a.getRight() - 104.0f, a.getY() + 1.0f, 100.0f, 14.0f), 13.0f, scr::text, juce::Justification::centredRight);
    }
};
} // namespace xazaui
