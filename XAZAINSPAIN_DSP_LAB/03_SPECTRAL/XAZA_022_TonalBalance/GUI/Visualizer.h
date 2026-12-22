// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Beam balance. Weights are the energy below 250 Hz and above 2.5 kHz; the ghost beam is the input before correction.
#pragma once
#include "XazaVisual.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Top, 170, "SCALES: LOW END ON THE LEFT PAN, TREBLE ON THE RIGHT; THE POINTER IS THE TILT OF THE OUTPUT" };

struct Scene
{
    float t0 = 0.0f, t1 = 0.0f, lo = 0.0f, hi = 0.0f;
    void draw (Graphics& g, Rect a, const Frame& f, auto&)
    {
        const float l = Frame::mean (f.out, 30, 250), h = Frame::mean (f.out, 2500, 16000); t0 = ease (t0, juce::jlimit (-0.3f, 0.3f, (Frame::mean (f.in, 2500, 16000) - Frame::mean (f.in, 30, 250)) * 0.75f), f.dt, 0.35f); t1 = ease (t1, juce::jlimit (-0.3f, 0.3f, (h - l) * 0.75f), f.dt, 0.35f); lo = ease (lo, l, f.dt, 0.1f); hi = ease (hi, h, f.dt, 0.1f);
        const Pt c (a.getCentreX(), a.getY() + 44.0f); const float R = a.getWidth() * 0.30f; auto end = [&] (float t, float s) { return Pt (c.x + s * R * std::cos (t), c.y + s * R * std::sin (t)); };
        line (g, end (t0, -1), end (t0, 1), 2.0f, scr::text.withAlpha (0.22f)); Path post; post.addTriangle (c.x, c.y, c.x - 9.0f, a.getBottom() - 12.0f, c.x + 9.0f, a.getBottom() - 12.0f); fill (g, post, scr::green.withAlpha (0.65f)); g.setColour (scr::green); g.fillRoundedRectangle (c.x - 56.0f, a.getBottom() - 13.0f, 112.0f, 8.0f, 4.0f);
        ink (g, trace (31, [&] (int i) { return polar (c, -74.0f, 0.5f * ((float) i / 15.0f - 1.0f)); }), 1.0f, scr::dim); for (int k = -4; k <= 4; ++k) line (g, polar (c, -74.0f, 0.12f * (float) k), polar (c, k == 0 ? -84.0f : -79.0f, 0.12f * (float) k), 1.2f, scr::dim); line (g, c, polar (c, -70.0f, t1 * 1.6f), 2.0f, scr::red);
        line (g, end (t1, -1), end (t1, 1), 5.0f, scr::green); dot (g, c, 8.0f, scr::green); dot (g, c, 3.5f, scr::background);
        for (float s : { -1.0f, 1.0f }) { const Pt e = end (t1, s), pan (e.x, e.y + 62.0f); const float w = 62.0f; line (g, e, pan.translated (-w, 0), 1.0f, scr::green); line (g, e, pan.translated (w, 0), 1.0f, scr::green); Path d; d.startNewSubPath (pan.x - w, pan.y); d.quadraticTo (pan.x, pan.y + 26.0f, pan.x + w, pan.y); d.closeSubPath(); fill (g, d, scr::green);
            const float v = s < 0 ? lo : hi; float y = pan.y; for (int k = 0; k < 5; ++k) { const float q = unit (v * 5.0f - (float) k); if (q <= 0.0f) break; const float ww = (44.0f - 7.0f * (float) k), hh = 9.0f * q; y -= hh; g.setColour (hue (s < 0 ? 1 : 2).withAlpha (0.9f)); g.fillRoundedRectangle (pan.x - ww * 0.5f, y, ww, hh - 1.0f, 2.0f); } words (g, s < 0 ? "LOW" : "HIGH", Rect (60, 12).withCentre (pan.translated (s * 92.0f, 4.0f)), 10.5f, scr::dim); }
    }
};
} // namespace xazaui
