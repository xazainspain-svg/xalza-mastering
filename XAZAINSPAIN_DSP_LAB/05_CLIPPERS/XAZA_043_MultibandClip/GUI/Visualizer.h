// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Low, mid and high run through the scissors; the ribbon thickness is the band level, and paper scraps fly when the clipper cuts.
#pragma once
#include "Xaza3D.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 150, "THREE RIBBONS, THREE CUTS: THE SCRAPS ARE THE CLIPPED PEAKS" };

struct Scene
{
    World w;
    struct Scrap { V p, v; float r, s; int k; }; std::vector<Scrap> scraps; juce::Random rnd { 43 }; float open = 0.0f, due = 0.0f;
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        const float lim[] = { 25.0f, value (p, "xoLow"), value (p, "xoHigh"), 20000.0f }, cut = f.live ? ramp (p.meters().colourDb.load(), -58.0f, -14.0f) : 0.0f; w.begin (a, f, { .pitch = 0.60f, .yaw = 0.0f, .sway = 0.05f, .lift = -0.08f, .size = 0.92f }); w.base (-0.62f, 0.2f); const float X = w.ax * 0.96f, sx = w.ax * 0.22f; open = ease (open, 0.12f + 0.42f * (0.5f + 0.5f * std::sin ((float) f.time * 14.0f)) * cut, f.dt, 0.02f); due += cut * f.dt * 40.0f;
        for (int k = 0; k < 3; ++k)
        {
            const float z = 0.78f - 0.78f * (float) k; const auto col = hue (k); auto hgt = [&] (int back) { return 0.05f + 0.55f * Frame::mean (f.fall[(size_t) juce::jlimit (0, Frame::fallN - 1, back)], lim[k], lim[k + 1]); }; const float lid = juce::jmin (hgt (0), 0.52f - 0.24f * cut);
            auto ribbon = [&] (float x0, float x1, int n, auto top, auto tone) { w.set (col, 0.5f); w.mesh (n, 6, [&] (int i, int j) { const float x = x0 + (x1 - x0) * (float) i / (float) (n - 1), t = top (i); const float zz[] = { 0.28f, 0.28f, 0.26f, -0.26f, -0.28f, -0.28f }, yy[] = { 0.0f, t, t + 0.02f, t + 0.02f, t, 0.0f }; return V { x, -0.60f + yy[j], z + zz[j] }; }, [&] (int i, int) { return tone (i); }); };
            ribbon (-X, sx - 0.1f, 80, [&] (int i) { return hgt ((79 - i) * 26 / 79); }, [&] (int i) { return mix (col, scr::background, 0.35f - 0.35f * (float) i / 79.0f); }); ribbon (sx + 0.30f, X, 30, [&] (int) { return lid; }, [&] (int i) { return i % 4 ? col : mix (col, scr::background, 0.4f); });
            if (due > 1.0f) { due -= 1.0f; scraps.push_back ({ { sx + 0.1f, -0.60f + lid, z }, { 0.5f + rnd.nextFloat(), 1.2f + 1.3f * rnd.nextFloat(), rnd.nextFloat() - 0.5f }, rnd.nextFloat() * 6.0f, 0.05f + 0.09f * rnd.nextFloat(), k }); }
            for (float s : { -1.0f, 1.0f }) { w.push(); w.move ({ sx + 0.12f, -0.56f + lid, z + 0.30f }); w.rotZ (-s * open); w.set (mix (scr::text, scr::panel, 0.1f), 1.0f); Path b; b.startNewSubPath (0.05f, s * 0.05f); b.lineTo (-0.62f, 0.0f); b.lineTo (0.05f, -s * 0.06f); b.lineTo (0.24f, -s * 0.08f); b.lineTo (0.24f, -s * 0.02f); b.closeSubPath(); w.push(); w.move ({ 0, 0, 0.02f * s }); w.slab (b, 0.035f); w.pop(); w.set (scr::red, 0.7f); w.push(); w.move ({ 0.38f, -s * 0.13f, 0.02f * s }); w.rotX (halfPi); w.torus ({}, 0.13f, 0.034f, 20, 7); w.pop(); w.pop(); } w.set (scr::background, 1.0f); w.ball ({ sx + 0.12f, -0.56f + lid, z + 0.34f }, 0.035f);
        }
        for (auto& s : scraps) { s.v.y -= 4.5f * f.dt; s.p = s.p + s.v * f.dt; s.r += 7.0f * f.dt; w.push(); w.move (s.p); w.rotZ (s.r); w.rotX (s.r * 0.7f); w.set (hue (s.k), 0.4f); w.box ({}, { s.s, 0.012f, s.s * 0.6f }); w.pop(); } std::erase_if (scraps, [] (const Scrap& s) { return s.p.y < -0.62f; }); w.end (g);
    }
};
} // namespace xazaui
