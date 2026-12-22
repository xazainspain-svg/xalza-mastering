// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Landscape of the last output spectra: the newest ridge stands in front.
#pragma once
#include "XazaVisual.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 150, "OUTPUT SPECTRUM, LAST 2.5 SECONDS" };

struct Scene
{
    void draw (Graphics& g, Rect a, const Frame& f, auto&)
    {
        for (int k = Frame::fallN - 1; k >= 0; --k)
        {
            const float z = (float) k / (float) (Frame::fallN - 1), y = a.getBottom() - 6.0f - z * a.getHeight() * 0.62f, in = 14.0f + z * a.getWidth() * 0.09f, h = a.getHeight() * (0.60f - 0.32f * z);
            auto p = trace (Frame::bands * 2, [&] (int i) { const float b = (float) i * 0.5f; return Pt (a.getX() + in + (a.getWidth() - 2 * in) * b / 47.5f, y - h * std::pow (Frame::at (f.fall[(size_t) k], b), 1.4f)); });
            auto body = p; body.lineTo (a.getRight() - in, y + 3); body.lineTo (a.getX() + in, y + 3); body.closeSubPath();
            fill (g, body, mix (scr::panel, scr::green, 0.05f * (1.0f - z))); ink (g, p, k == 0 ? 2.0f : 1.0f, mix (scr::green, scr::panel, z * 0.88f));
        }
    }
};
} // namespace xazaui
