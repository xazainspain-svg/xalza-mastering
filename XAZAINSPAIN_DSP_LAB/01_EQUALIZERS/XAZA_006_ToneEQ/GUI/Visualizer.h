// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// The dial of an old receiver: the lamp behind the glass follows the output spectrum, two pointers the brightness before and after.
#pragma once
#include "XazaVisual.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 132, "TUNING GLASS: POINTERS AT THE CENTRE OF THE TONE, *BEFORE* AND *AFTER*" };

struct Scene
{
    static std::vector<Colour> keys() { return { scr::text, scr::red }; }
    float x0 = 24.0f, x1 = 24.0f;
    static float centre (const Frame::Bands& b) { float s = 0, w = 1.0e-3f; for (int i = 0; i < Frame::bands; ++i) { const float v = b[(size_t) i] * b[(size_t) i]; s += v * (float) i; w += v; } return s / w; }
    void draw (Graphics& g, Rect a, const Frame& f, auto&)
    {
        a = a.reduced (16.0f, 8.0f).withTrimmedTop (10.0f); auto at = [&] (float b) { return a.getX() + a.getWidth() * b / 47.0f; };
        if (f.live) { x0 = ease (x0, centre (f.in), f.dt, 0.3f); x1 = ease (x1, centre (f.out), f.dt, 0.3f); }
        for (int i = 0; i < Frame::bands; ++i) glow (g, { at ((float) i), a.getCentreY() }, a.getHeight() * (0.25f + 0.65f * f.out[(size_t) i]), scr::green.withAlpha (0.42f * f.out[(size_t) i]));
        const float marks[] = { 30, 40, 60, 80, 100, 150, 200, 300, 400, 600, 800, 1000, 1500, 2000, 3000, 4000, 6000, 8000, 10000, 15000, 20000 };
        for (float m : marks) { const bool big = m == 100 || m == 1000 || m == 10000 || m == 40 || m == 400 || m == 4000; const float x = at (Frame::bandAt (m)); line (g, { x, a.getY() + 16 }, { x, a.getY() + (big ? 34.0f : 26.0f) }, big ? 1.8f : 1.0f, scr::text); if (big) words (g, m < 1000 ? juce::String ((int) m) : juce::String ((int) (m / 1000)) + "k", Rect (40, 14).withCentre ({ x, a.getY() + 44 }), 12.0f, scr::text); }
        line (g, { a.getX(), a.getY() + 16 }, { a.getRight(), a.getY() + 16 }, 1.0f, scr::text);
        g.setColour (scr::text.withAlpha (0.9f)); g.fillRect (at (x0) - 1.0f, a.getY() + 4, 2.0f, a.getHeight() - 8); g.setColour (scr::red); g.fillRect (at (x1) - 1.5f, a.getY() + 4, 3.0f, a.getHeight() - 8);
        for (int k = 0; k < 4; ++k) line (g, { a.getX(), a.getBottom() - 6.0f * (float) k - 4 }, { a.getRight(), a.getBottom() - 6.0f * (float) k - 4 }, 0.6f, scr::text.withAlpha (0.12f));
    }
};
} // namespace xazaui
