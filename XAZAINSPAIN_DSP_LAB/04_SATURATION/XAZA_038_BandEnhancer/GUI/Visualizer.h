// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Windows light up with the output spectrum; the neon sign on the roof of each enhanced band shines with its amount.
#pragma once
#include "Xaza3D.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 150, "CITY AT NIGHT: EACH TOWER IS A REGION, NEON = THE FIVE ENHANCED BANDS" };

struct Scene
{
    World w;
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        const int n = 24; w.begin (a, f, { .pitch = 0.30f, .yaw = 0.0f, .sway = 0.12f }); w.base (-1.0f, 0.55f); const float dx = 1.92f * w.ax / (float) n; juce::Random rnd (38); float roof[24], zz[24]; for (int i = 0; i < 60; ++i) dot (g, { a.getX() + rnd.nextFloat() * a.getWidth(), a.getY() + 14.0f + rnd.nextFloat() * a.getHeight() * 0.4f }, 0.5f + 0.7f * rnd.nextFloat(), scr::text.withAlpha (0.35f)); auto X = [&] (int i) { return dx * ((float) i - 11.5f); };
        for (int i = 0; i < n; ++i)
        {
            const float h = 0.62f + 0.75f * rnd.nextFloat(), v = Frame::at (f.out, 47.0f * ((float) i + 0.5f) / (float) n), z = zz[i] = i % 2 ? -0.45f : 0.25f, hw = dx * 0.40f; roof[i] = -1.0f + h; w.set (mix (scr::background, scr::green, 0.20f + 0.06f * (float) (i % 3)), 0.4f); w.box ({ X (i), -1.0f + h * 0.5f, z }, { hw, h * 0.5f, 0.28f }, 0.015f); if (i % 3 == 0) { w.box ({ X (i), roof[i] + 0.05f, z }, { hw * 0.55f, 0.06f, 0.15f }, 0.01f); }
            const int rows = (int) (h / 0.125f), lit = juce::roundToInt (v * (float) rows * 1.25f); for (int side = 0; side < 3; ++side) for (int r = 0; r < rows; ++r) for (int c = 0; c < (side ? 3 : 4); ++c) { const bool on = r < lit && rnd.nextFloat() < 0.86f; const float tint = rnd.nextFloat(), y = -0.93f + 0.125f * (float) r, e = on ? 1.0f : 0.0f; w.set (on ? mix (serB, scr::green, tint * 0.6f) : mix (scr::background, scr::text, 0.10f), 0.3f, e); if (side == 0) { const float x = X (i) - hw * 0.80f + hw * 0.44f * (float) c; w.quad ({ x, y, z + 0.284f }, { x + hw * 0.30f, y, z + 0.284f }, { x + hw * 0.30f, y + 0.07f, z + 0.284f }, { x, y + 0.07f, z + 0.284f }); } else { const float x = X (i) + (side == 1 ? hw : -hw) * 1.012f, q = z - 0.22f + 0.16f * (float) c; w.quad ({ x, y, q }, { x, y, q + 0.10f }, { x, y + 0.07f, q + 0.10f }, { x, y + 0.07f, q }); } }
        }
        const auto q = p.readParams(); std::pair<V, float> sign[5]; for (int k = 0; k < 5; ++k) { const float b = Frame::bandAt ((float) q.freqHz[(size_t) k]) / 47.0f, on = ramp ((float) q.gainDb[(size_t) k], 0.0f, 10.0f) * (0.45f + 0.55f * Frame::at (f.out, b * 47.0f)); const int i = juce::jlimit (0, n - 1, (int) (b * (float) n)); const V c { X (i), juce::jmin (0.62f, roof[i] + 0.34f), zz[i] + 0.12f }; sign[k] = { c, on }; const auto col = hue (k); w.set (scr::dim, 0.5f); w.rod ({ c.x, roof[i], c.z }, { c.x, c.y - 0.19f, c.z }, 0.022f); w.flare (c, 0.75f, col.withAlpha (0.55f * on)); w.push(); w.move (c); w.rotX (halfPi); w.set (mix (mix (scr::panel, col, 0.35f), col, on), 0.6f, on); w.torus ({}, 0.19f, 0.034f, 28, 8); w.pop(); }
        w.end (g); for (int k = 0; k < 5; ++k) w.label (g, sign[k].first, juce::String (k + 1), 12.0f, mix (scr::dim, juce::Colours::white, sign[k].second));
    }
};
} // namespace xazaui
