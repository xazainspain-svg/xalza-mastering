// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Woven net over frequency; the live gain of the six bands and of the wide compressor deforms it.
#pragma once
#include "XazaVisual.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 150, "ELASTIC MESH: EVERY BAND PULLS OR PUSHES THE THREADS WHERE IT WORKS" };

struct Scene
{
    float o[6] {}, comp = 0.0f;
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        float at[6]; comp = ease (comp, p.meters().compGrDb.load(), f.dt, 0.06f);
        for (int i = 0; i < 6; ++i) { const auto id = "b" + juce::String (i + 1); at[i] = Frame::bandAt (value (p, id + "Freq")) / 47.0f; o[i] = ease (o[i], value (p, id + "On") > 0.5f ? p.meters().offsetDb[(size_t) i].load() + value (p, id + "Gain") : 0.0f, f.dt, 0.05f); }
        const int nx = 48, ny = 9; auto node = [&] (int ix, int iy)
        {
            const float u = (float) ix / (float) (nx - 1), v = (float) iy / (float) (ny - 1); float d = -comp * 0.4f; for (int i = 0; i < 6; ++i) { const float e = (u - at[i]) / 0.07f; d -= o[i] * std::exp (-e * e); }
            const float bell = std::sin (v * juce::MathConstants<float>::pi); return Pt (a.getX() + u * a.getWidth(), a.getY() + 14.0f + v * (a.getHeight() - 20.0f) + d * 4.2f * bell + 13.0f * f.out[(size_t) ix] * std::sin (v * 9.0f + (float) f.time * 7.0f + u * 20.0f) * bell);
        };
        for (int y = 0; y < ny; ++y) ink (g, trace (nx, [&] (int x) { return node (x, y); }), 1.1f, (y % 2 ? serA : scr::green).withAlpha (0.75f));
        for (int x = 0; x < nx; ++x) ink (g, trace (ny, [&] (int y) { return node (x, y); }), 0.7f + 1.8f * f.out[(size_t) x], (x % 2 ? serA : scr::green).withAlpha (0.25f + 0.6f * f.out[(size_t) x]));
    }
};
} // namespace xazaui
