// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Low, mid and high run through the scissors; the ribbon height is the band level, and paper scraps fall when the clipper cuts.
#pragma once
#include "XazaVisual.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 150, "THREE RIBBONS, THREE CUTS: THE SCRAPS ARE THE CLIPPED PEAKS" };

struct Scene
{
    struct Scrap { float x, y, vy, r, w; int k; }; std::vector<Scrap> scraps; juce::Random rnd { 43 }; float open = 0.0f, due = 0.0f;
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        const float lim[] = { 25.0f, value (p, "xoLow"), value (p, "xoHigh"), 20000.0f }, cut = f.live ? ramp (p.meters().colourDb.load(), -58.0f, -14.0f) : 0.0f, sx = a.getX() + a.getWidth() * 0.60f; open = ease (open, 0.10f + 0.42f * (0.5f + 0.5f * std::sin ((float) f.time * 14.0f)) * cut, f.dt, 0.02f); due += cut * f.dt * 40.0f;
        for (int k = 0; k < 3; ++k)
        {
            const float cy = a.getY() + 20.0f + (a.getHeight() - 26.0f) * ((float) k + 0.5f) / 3.0f, H = (a.getHeight() - 30.0f) / 3.0f; const auto col = hue (k); Path rib, after; const int n = 90;
            auto hgt = [&] (int back) { return H * (0.10f + 0.42f * Frame::mean (f.fall[(size_t) juce::jlimit (0, Frame::fallN - 1, back)], lim[2 - k], lim[3 - k])); }; for (int i = 0; i <= n; ++i) { const float u = (float) i / (float) n, x = a.getX() + (sx - a.getX()) * u, h = hgt ((n - i) * 26 / n); if (i == 0) rib.startNewSubPath (x, cy - h); else rib.lineTo (x, cy - h); } for (int i = n; i >= 0; --i) rib.lineTo (a.getX() + (sx - a.getX()) * (float) i / (float) n, cy + hgt ((n - i) * 26 / n)); rib.closeSubPath(); fill (g, rib, col.withAlpha (0.8f));
            const float o = juce::jmin (hgt (0), H * (0.42f - 0.22f * cut)); after.addRectangle (sx + 34.0f, cy - o, a.getRight() - sx - 34.0f, 2 * o); fill (g, after, col); for (float x = sx + 44.0f; x < a.getRight(); x += 16.0f) line (g, { x, cy - o }, { x, cy + o }, 1.0f, scr::background.withAlpha (0.25f)); if (due > 1.0f) { due -= 1.0f; scraps.push_back ({ sx + 20.0f, cy - o, -30.0f - 40.0f * rnd.nextFloat(), rnd.nextFloat() * 6.0f, 4.0f + 8.0f * rnd.nextFloat(), k }); }
            for (float s : { -1.0f, 1.0f }) { const Pt piv (sx + 6.0f, cy); Path b; b.startNewSubPath (0, 0); b.lineTo (-34.0f, -3.5f); b.lineTo (-36.0f, 0.5f); b.lineTo (0, 4.0f); b.closeSubPath(); b.addEllipse (10.0f, -1.0f, 15.0f, 10.0f); b.applyTransform (juce::AffineTransform::scale (1.0f, s).rotated (s * open).translated (piv)); fill (g, b, scr::text); } dot (g, { sx + 6.0f, cy }, 2.2f, scr::background);
        }
        for (auto& s : scraps) { s.vy += 260.0f * f.dt; s.y += s.vy * f.dt; s.x += 46.0f * f.dt; s.r += 7.0f * f.dt; Path q; q.addRectangle (-s.w * 0.5f, -2.0f, s.w, 4.0f); q.applyTransform (juce::AffineTransform::rotation (s.r).translated (s.x, s.y)); fill (g, q, hue (s.k)); } std::erase_if (scraps, [&] (const Scrap& s) { return s.y > a.getBottom() + 10.0f; });
    }
};
} // namespace xazaui
