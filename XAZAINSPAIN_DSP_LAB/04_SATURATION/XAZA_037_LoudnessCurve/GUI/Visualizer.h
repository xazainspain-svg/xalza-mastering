// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Inflation: RMS of the output fills the balloon; the glass skin around or inside it is the size the input would have.
#pragma once
#include "Xaza3D.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Right, 230, "THE BALLOON GROWS WITH THE LOUDNESS, THE GLASS ONE IS THE INPUT" };

struct Scene
{
    World w;
    float in = 0.0f, out = 0.0f;
    void draw (Graphics& g, Rect a, const Frame& f, auto&)
    {
        in = ease (in, f.inLevel(), f.dt, 0.12f); out = ease (out, f.level(), f.dt, 0.12f); w.begin (a, f, { .pitch = 0.16f, .yaw = 0.0f, .sway = 0.4f }); const float low = -juce::jmin (1.75f, w.ay * 0.80f); w.ground (low, mix (scr::panel, scr::text, 0.12f), 0.35f); const float sw = 0.05f * std::sin ((float) f.time * 1.1f); const V knot { sw, low + 1.0f, 0 };
        auto shape = [&] (float v) { const float r = 0.22f + 0.66f * v; std::vector<Pt> q; for (int i = 0; i <= 18; ++i) { const float t = 3.14159f * (float) i / 18.0f, y = -std::cos (t), k = std::sin (t) * (y < 0 ? 1.0f - 0.28f * y * y * -y : 1.0f); q.push_back ({ r * k, r * 1.2f * (y + 1.0f) }); } w.lathe (knot, q, 34); };
        w.set (mix (scr::green, scr::red, 0.35f * out), 1.0f, 0.05f); shape (out); w.rod (knot - V { 0, 0.08f, 0 }, knot + V { 0, 0.03f, 0 }, 0.085f, 0.03f); w.set (scr::text.withAlpha (0.22f), 1.0f); shape (in);
        std::vector<V> cord; for (int i = 0; i < 24; ++i) { const float u = (float) i / 23.0f; cord.push_back ({ sw * (1 - u) + 0.07f * std::sin (u * 7.0f + (float) f.time) * (1.0f - u), knot.y - 0.06f - 0.82f * u, 0.05f * std::cos (u * 6.0f) * (1.0f - u) }); } w.set (scr::text, 0.4f); w.tube (cord, 0.012f, 5); w.set (mix (scr::panelEdge, scr::text, 0.4f), 0.9f); w.lathe ({ 0, low, 0 }, { { 0.34f, 0.0f }, { 0.34f, 0.05f }, { 0.15f, 0.10f }, { 0.10f, 0.18f }, { 0.0f, 0.18f } });
        w.end (g); const Rect bar (a.getX() + 18.0f, a.getBottom() - 32.0f, a.getWidth() - 36.0f, 8.0f); g.setColour (scr::panelEdge); g.fillRoundedRectangle (bar, 4.0f); g.setColour (f.outPeak > -0.3f ? scr::red : serB); g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * ramp (f.ago (0.0f).out, -48.0f, 0.0f)), 4.0f); words (g, signedDb (f.live ? f.outRms - f.inRms : 0.0f) + " LOUDER", Rect (150, 14).withCentre ({ a.getCentreX(), a.getBottom() - 12.0f }), 11.0f, scr::text);
    }
};
} // namespace xazaui
