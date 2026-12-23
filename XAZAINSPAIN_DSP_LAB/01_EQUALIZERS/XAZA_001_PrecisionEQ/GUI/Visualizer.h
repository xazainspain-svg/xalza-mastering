// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Mountain range of the last output spectra: the newest ridge stands in front.
#pragma once
#include "Xaza3D.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 150, "OUTPUT SPECTRUM, LAST 2.5 SECONDS" };

struct Scene
{
    World w;
    void draw (Graphics& g, Rect a, const Frame& f, auto&)
    {
        w.begin (a, f, { .pitch = 0.46f, .yaw = 0.0f, .sway = 0.05f }); w.fog = 0.16f; w.set (scr::green, 0.5f);
        auto h = [&] (int i, int j) { return std::pow (Frame::at (f.fall[(size_t) j], (float) i * 0.5f), 1.5f); };
        w.mesh (95, Frame::fallN, [&] (int i, int j) { return V { w.ax * 0.97f * ((float) i / 47.0f - 1.0f), -0.62f + 1.15f * h (i, j), 0.55f - 0.075f * (float) j }; }, [&] (int i, int j) { const float v = h (i, j); return mix (mix (scr::panel, scr::green, 0.22f + 1.1f * unit (v)), scr::text, ramp (v, 0.55f, 1.0f)); });
        for (int i = 0; i < 94; ++i) w.hair ({ w.ax * 0.97f * ((float) i / 47.0f - 1.0f), -0.61f + 1.15f * h (i, 0), 0.56f }, { w.ax * 0.97f * ((float) (i + 1) / 47.0f - 1.0f), -0.61f + 1.15f * h (i + 1, 0), 0.56f }, 1.8f, scr::green);
        w.end (g);
    }
};
} // namespace xazaui
