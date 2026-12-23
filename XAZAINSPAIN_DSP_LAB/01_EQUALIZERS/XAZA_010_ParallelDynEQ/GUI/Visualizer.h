// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Woven cloth over frequency; the live gain of the six bands and of the wide compressor deforms it, the output makes it tremble.
#pragma once
#include "Xaza3D.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 150, "ELASTIC CLOTH: EVERY BAND PULLS OR PUSHES IT WHERE IT WORKS" };

struct Scene
{
    World w;
    float o[6] {}, comp = 0.0f;
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        float at[6]; comp = ease (comp, p.meters().compGrDb.load(), f.dt, 0.06f);
        for (int i = 0; i < 6; ++i) { const auto id = "b" + juce::String (i + 1); at[i] = Frame::bandAt (value (p, id + "Freq")) / 47.0f; o[i] = ease (o[i], value (p, id + "On") > 0.5f ? p.meters().offsetDb[(size_t) i].load() + value (p, id + "Gain") : 0.0f, f.dt, 0.05f); }
        w.begin (a, f, { .pitch = 0.62f, .yaw = 0.0f, .sway = 0.05f }); w.ground (-1.35f, mix (scr::panel, scr::text, 0.10f)); const int nx = 97, ny = 13;
        w.set (scr::green, 0.5f); w.mesh (nx, ny, [&] (int ix, int iy)
        {
            const float u = (float) ix / (float) (nx - 1), v = (float) iy / (float) (ny - 1), bell = std::sin (v * 3.14159f); float d = comp * 0.05f; for (int i = 0; i < 6; ++i) { const float e = (u - at[i]) / 0.05f; d += o[i] * std::exp (-e * e) * 0.085f; }
            return V { w.ax * 0.95f * (2 * u - 1), juce::jlimit (-1.2f, 1.2f, d) * bell + 0.14f * Frame::at (f.out, u * 47.0f) * std::sin (v * 9.0f + (float) f.time * 7.0f + u * 40.0f) * bell, 1.15f - 2.3f * v };
        }, [&] (int ix, int iy) { return mix (ix % 8 < 2 || iy % 4 == 0 ? serA : scr::green, scr::text, 0.5f * Frame::at (f.out, (float) ix * 0.49f)); });
        w.set (mix (scr::panelEdge, scr::text, 0.5f), 0.9f); for (float z : { -1.17f, 1.17f }) w.rod ({ -w.ax * 0.96f, 0, z }, { w.ax * 0.96f, 0, z }, 0.045f); w.end (g);
    }
};
} // namespace xazaui
