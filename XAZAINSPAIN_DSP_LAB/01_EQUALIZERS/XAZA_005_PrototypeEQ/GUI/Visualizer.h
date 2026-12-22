// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// The measured gain drawn like a cam on a blueprint: the dashed circle is 0 dB.
#pragma once
#include "XazaVisual.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Right, 250, "POLAR DRAWING: ANGLE = FREQUENCY, RADIUS = GAIN" };

struct Scene
{
    void draw (Graphics& g, Rect a, const Frame& f, auto&)
    {
        const Pt c = a.getCentre(); const float r = a.getWidth() * 0.29f, unitR = a.getWidth() * 0.0095f;
        for (int k = -2; k <= 2; ++k) ring (g, c, r + unitR * 6.0f * (float) k, k == 0 ? 1.4f : 0.7f, scr::text.withAlpha (k == 0 ? 0.6f : 0.2f));
        const float marks[] = { 50, 100, 200, 500, 1000, 2000, 5000, 10000 }; const char* names[] = { "50", "100", "200", "500", "1k", "2k", "5k", "10k" };
        for (int i = 0; i < 8; ++i) { const float an = 0.3f + 5.7f * Frame::bandAt (marks[i]) / 47.0f; line (g, polar (c, r * 0.25f, an), polar (c, a.getWidth() * 0.43f, an), 0.7f, scr::text.withAlpha (0.25f)); words (g, names[i], Rect (30, 12).withCentre (polar (c, a.getWidth() * 0.46f, an)), 9.5f, scr::dim); }
        auto cam = trace (142, [&] (int i) { const float b = (float) i / 3.0f; return polar (c, r + unitR * juce::jlimit (-14.0f, 12.0f, Frame::at (f.gain, b)), 0.3f + 5.7f * b / 47.0f); }); ink (g, cam, 2.0f, scr::green);
        auto body = trace (142, [&] (int i) { const float b = (float) i / 3.0f; return polar (c, r * (0.22f + 0.72f * Frame::at (f.out, b)), 0.3f + 5.7f * b / 47.0f); }); body.closeSubPath(); fill (g, body, scr::green.withAlpha (0.16f)); ink (g, body, 0.8f, scr::green.withAlpha (0.6f));
        line (g, c.translated (-9, 0), c.translated (9, 0), 1.0f, scr::text); line (g, c.translated (0, -9), c.translated (0, 9), 1.0f, scr::text);
        words (g, "0 dB", Rect (34, 12).withCentre (c.translated (0, -r - 8.0f)), 9.5f, scr::text);
    }
};
} // namespace xazaui
