// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// The measured gain and the output spectrum machined as cams; the wire circle of the upper one is 0 dB.
#pragma once
#include "Xaza3D.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Right, 250, "TWO CAMS ON ONE SHAFT: UPPER = GAIN, LOWER = OUTPUT; ANGLE = FREQUENCY" };

struct Scene
{
    World w;
    void draw (Graphics& g, Rect a, const Frame& f, auto&)
    {
        w.begin (a, f, { .pitch = 0.72f, .yaw = -0.3f, .sway = 0.35f, .size = 0.88f }); w.base (-1.75f, 0.35f); const float r = 0.62f, y1 = 0.62f, y0 = -0.62f; auto cam = [&] (float y, float thick, auto rad) { Path q = trace (142, [&] (int i) { const float b = (float) i / 3.0f; return polar ({}, rad (b), 0.3f + 5.7f * b / 47.0f); }); q.applyTransform (juce::AffineTransform::scale (1.0f, -1.0f)); q.closeSubPath(); w.push(); w.move ({ 0, y, 0 }); w.rotX (-halfPi); w.slab (q, thick); w.pop(); };
        w.set (scr::green, 0.8f); cam (y1, 0.30f, [&] (float b) { return r + 0.024f * juce::jlimit (-14.0f, 11.0f, Frame::at (f.gain, b)); }); w.set (mix (scr::green, scr::panel, 0.45f), 0.6f); cam (y0, 0.30f, [&] (float b) { return 0.24f + 0.66f * Frame::at (f.out, b); });
        w.set (mix (scr::text, scr::panel, 0.25f), 1.0f); w.rod ({ 0, -1.75f, 0 }, { 0, 1.35f, 0 }, 0.09f); w.set (scr::panel, 0.6f); for (float y : { y0, y1 }) w.rod ({ 0, y + 0.14f, 0 }, { 0, y + 0.27f, 0 }, 0.18f); w.set (mix (scr::text, scr::panel, 0.4f), 0.8f); w.lathe ({ 0, -1.75f, 0 }, { { 0.55f, 0.0f }, { 0.55f, 0.08f }, { 0.22f, 0.16f }, { 0.12f, 0.34f } });
        for (int k = -2; k <= 2; ++k) { std::vector<V> c; for (int i = 0; i < 64; ++i) { const float an = tau * (float) i / 64.0f, q = r + 0.144f * (float) k; c.push_back ({ q * std::sin (an), y1 + 0.17f, -q * std::cos (an) }); } w.wire (c, k == 0 ? 2.0f : 0.8f, scr::text.withAlpha (k == 0 ? 0.9f : 0.28f), true); }
        const float marks[] = { 50, 100, 200, 500, 1000, 2000, 5000, 10000 }; const char* names[] = { "50", "100", "200", "500", "1k", "2k", "5k", "10k" }; auto spot = [&] (int i, float q) { const float an = 0.3f + 5.7f * Frame::bandAt (marks[i]) / 47.0f; return V { q * std::sin (an), y1 + 0.17f, -q * std::cos (an) }; };
        for (int i = 0; i < 8; ++i) w.hair (spot (i, 0.84f), spot (i, 0.92f), 1.4f, scr::text.withAlpha (0.7f)); w.end (g); for (int i = 0; i < 8; ++i) w.label (g, spot (i, 1.0f), names[i], 10.0f, scr::text);
    }
};
} // namespace xazaui
