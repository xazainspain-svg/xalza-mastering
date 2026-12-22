// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Body waves = energy between 4 and 12 kHz at the output, tongue = reduction of the moment, marks on the skin = the last seconds of input.
#pragma once
#include "XazaVisual.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 150, "THE SNAKE HISSES WITH THE SIBILANCE AND LIES FLAT WHEN IT IS TAMED" };

struct Scene
{
    float phase = 0.0f, hiss = 0.0f, tongue = 0.0f;
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        hiss = ease (hiss, Frame::mean (f.out, 4000, 12000), f.dt, 0.08f); tongue = ease (tongue, ramp (-p.engine.reductionDb.load(), 0.3f, 8.0f), f.dt, 0.05f); phase += f.dt * (1.0f + 7.0f * hiss); const float cy = a.getCentreY() + 6.0f, x0 = a.getX() + 26.0f, L = a.getWidth() - 150.0f;
        auto at = [&] (float u) { return Pt (x0 + L * u, cy + (a.getHeight() * (0.06f + 0.36f * hiss)) * std::sin (u * 15.0f - phase) * (0.35f + 0.65f * std::sin (juce::jmin (1.0f, u * 1.1f) * 3.0f))); };
        for (int i = 0; i < 260; ++i) { const float u = (float) i / 259.0f, t = juce::jmin (1.0f, u * 3.0f), w = (3.0f + 13.0f * t) * (1.0f - 0.25f * ramp (u, 0.85f, 1.0f)); dot (g, at (u), w, scr::green); }
        for (int i = 4; i < 64; ++i) { const float u = (float) i / 66.0f; const auto& q = f.past[(size_t) (Frame::histN - 1 - (64 - i) * 3)]; const Pt c = at (u), n = at (u + 0.005f); Path d; const float s = (3.0f + 7.0f * juce::jmin (1.0f, u * 3.0f)) * (0.35f + 0.65f * ramp (q.in, -45.0f, -5.0f)); d.addQuadrilateral (-s, 0, 0, -s * 0.8f, s, 0, 0, s * 0.8f); d.applyTransform (juce::AffineTransform::rotation (std::atan2 (n.y - c.y, n.x - c.x)).translated (c)); fill (g, d, mix (scr::green, scr::background, 0.75f)); }
        const Pt h = at (1.0f).translated (16.0f, 0.0f); Path head; head.startNewSubPath (h.x - 26.0f, h.y - 11.0f); head.cubicTo (h.x - 6.0f, h.y - 27.0f, h.x + 22.0f, h.y - 17.0f, h.x + 32.0f, h.y - 2.0f); head.cubicTo (h.x + 32.0f, h.y + 5.0f, h.x - 4.0f, h.y + 26.0f, h.x - 26.0f, h.y + 11.0f); head.closeSubPath(); fill (g, head, scr::green); dot (g, h.translated (7.0f, -8.0f), 4.4f, serA); g.setColour (scr::background); g.fillRect (h.x + 6.2f, h.y - 11.5f, 1.8f, 7.0f);
        const float t = 6.0f + 44.0f * tongue; Path s; s.startNewSubPath (h.x + 31.0f, h.y); s.lineTo (h.x + 31.0f + t, h.y + 2.0f * std::sin ((float) f.time * 30.0f) * tongue); s.lineTo (h.x + 41.0f + t, h.y - 6.0f); s.startNewSubPath (h.x + 31.0f + t, h.y); s.lineTo (h.x + 41.0f + t, h.y + 6.0f); ink (g, s, 2.2f, scr::red);
    }
};
} // namespace xazaui
