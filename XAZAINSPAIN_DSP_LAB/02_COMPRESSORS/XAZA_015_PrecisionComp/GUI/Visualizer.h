// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Measures how much the dynamics shrink: upper jaw on the input, lower jaw on the output, 0 .. 24 dB with a tenth vernier.
#pragma once
#include "XazaVisual.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 150, "CALIPER: PEAK-TO-RMS DISTANCE OF THE *INPUT* AND OF THE *OUTPUT*" };

struct Scene
{
    void draw (Graphics& g, Rect a, const Frame& f, auto&)
    {
        a = a.reduced (18.0f, 0.0f); const float x0 = a.getX() + 60.0f, px = (a.getWidth() - 140.0f) / 24.0f, y = a.getCentreY() + 4.0f;
        const Rect beam (x0 - 60.0f, y - 14.0f, a.getWidth(), 28.0f); g.setGradientFill (juce::ColourGradient (mix (scr::panel, scr::text, 0.42f), 0, beam.getY(), mix (scr::panel, scr::text, 0.2f), 0, beam.getBottom(), false)); g.fillRect (beam);
        for (int i = 0; i <= 240; ++i) if (i % 2 == 0) { const float x = x0 + px * (float) i * 0.1f, h = i % 10 == 0 ? 11.0f : (i % 10 == 5 ? 8.0f : 5.0f); line (g, { x, beam.getY() }, { x, beam.getY() + h }, i % 10 == 0 ? 1.2f : 0.6f, scr::background); if (i % 40 == 0) words (g, juce::String (i / 10), Rect (24, 12).withCentre ({ x, beam.getBottom() - 7 }), 10.0f, scr::background); }
        auto jaw = [&] (float db, bool up, Colour col) { const float x = x0 + px * juce::jlimit (0.0f, 24.0f, db), d = up ? -1.0f : 1.0f, y0 = up ? beam.getY() : beam.getBottom(); Path q; q.startNewSubPath (x, y0); q.lineTo (x, y0 + d * 38.0f); q.lineTo (x + 13.0f, y0 + d * 22.0f); q.lineTo (x + 30.0f, y0); q.closeSubPath(); fill (g, q, col); Path z; z.startNewSubPath (x0, y0); z.lineTo (x0, y0 + d * 38.0f); z.lineTo (x0 - 13.0f, y0 + d * 22.0f); z.lineTo (x0 - 30.0f, y0); z.closeSubPath(); fill (g, z, mix (scr::panel, scr::text, 0.5f));
            const float ly = y0 + d * 27.0f; line (g, { x0 + 2, ly }, { x - 2, ly }, 1.2f, col); words (g, juce::String (db, 1) + " dB", Rect (70, 14).withCentre ({ (x0 + x) * 0.5f, ly - 8.0f * d * (up ? -1.0f : 1.0f) }), 12.0f, col); line (g, { x, beam.getY() }, { x, beam.getBottom() }, 1.6f, col); };
        jaw (f.inCrest, true, serB); jaw (f.outCrest, false, scr::green);
    }
};
} // namespace xazaui
