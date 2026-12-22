// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Cross-section of two woofers driven by the low end of each output channel; the rings between them are the four bands of side content.
#pragma once
#include "XazaVisual.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 170, "TWO SUBWOOFERS: IF THE CONES MOVE TOGETHER, THE BASS IS MONO" };

struct Scene
{
    float l = 0.0f, r = 0.0f, w[4] {};
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        auto low = [&] (const auto& x) { float s = 0.0f; for (int i = 0; i < 160; ++i) s += x[(size_t) (Frame::waveN - 160 + i)]; return s / 160.0f; }; const float k = 2.4f; l = ease (l, juce::jlimit (-1.0f, 1.0f, k * low (f.outL)), f.dt, 0.025f); r = ease (r, juce::jlimit (-1.0f, 1.0f, k * low (f.outR)), f.dt, 0.025f); const float cy = a.getCentreY() + 6.0f, h = a.getHeight() * 0.38f;
        for (float s : { -1.0f, 1.0f }) { const float x0 = a.getCentreX() + s * a.getWidth() * 0.40f, m = (s < 0 ? l : r) * 20.0f; auto X = [&] (float d) { return x0 - s * d; }; const auto col = s < 0 ? serA : serB; for (int i = 0; i < 6; ++i) { Path q; const float R = 26.0f + 27.0f * (float) i + std::fmod ((float) f.time * 46.0f, 27.0f); q.addCentredArc (X (30.0f), cy, R, R, 0, s < 0 ? 0.35f * halfPi : -1.65f * halfPi, s < 0 ? 1.65f * halfPi : -0.35f * halfPi, true); ink (g, q, 2.0f + 3.0f * std::abs (m) / 20.0f, col.withAlpha (juce::jlimit (0.0f, 1.0f, (0.10f + 0.045f * std::abs (m)) * (1.0f - R / 200.0f)))); }
            g.setColour (scr::text.withAlpha (0.75f)); g.fillRect (Rect (6.0f, 2 * h + 8.0f).withCentre ({ X (30.0f), cy })); g.setColour (scr::background); g.fillRect (Rect (8.0f, 2 * h - 10.0f).withCentre ({ X (30.0f), cy })); Path cone; cone.startNewSubPath (X (30.0f), cy - h + 5.0f); cone.quadraticTo (X (34.0f + m), cy - h - 1.0f, X (28.0f + m), cy - h + 13.0f); cone.lineTo (X (-6.0f + m), cy - 13.0f); cone.lineTo (X (-6.0f + m), cy + 13.0f); cone.lineTo (X (28.0f + m), cy + h - 13.0f); cone.quadraticTo (X (34.0f + m), cy + h + 1.0f, X (30.0f), cy + h - 5.0f); ink (g, cone, 4.0f, col); Path cap; cap.addCentredArc (X (-2.0f + m), cy, 11.0f, 14.0f, 0, s < 0 ? 0.0f : -tau * 0.5f, s < 0 ? tau * 0.5f : 0.0f, true); fill (g, cap, col); g.setColour (scr::dim); g.fillRect (Rect (30.0f, 34.0f).withCentre ({ X (-34.0f), cy })); g.setColour (scr::text); g.fillRect (Rect (18.0f, 12.0f).withCentre ({ X (-14.0f + m), cy })); }
        for (int i = 0; i < 4; ++i) { w[i] = ease (w[i], ramp (p.engine.sideToMidDb[(size_t) i].load(), -40.0f, 0.0f), f.dt, 0.12f); const Pt c (a.getCentreX() + 74.0f * ((float) i - 1.5f), cy); const float R = 5.0f + 28.0f * w[i]; g.setColour (hue (i + 1).withAlpha (0.25f)); g.fillEllipse (Rect (2 * R, 60.0f).withCentre (c)); g.setColour (hue (i + 1)); g.drawEllipse (Rect (2 * R, 60.0f).withCentre (c), 2.0f); line (g, { c.x, c.y - 30.0f }, { c.x, c.y + 30.0f }, 2.0f, scr::text); const float corr = p.engine.correlation[(size_t) i].load(); words (g, juce::String (corr, 2), Rect (60, 13).withCentre ({ c.x, cy + 44.0f }), 11.0f, corr < 0.0f ? scr::red : scr::text); }
    }
};
} // namespace xazaui
