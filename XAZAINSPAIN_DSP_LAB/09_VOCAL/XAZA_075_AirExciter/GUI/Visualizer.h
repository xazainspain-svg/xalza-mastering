// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// The glass fizzes only with what the exciter adds; the liquid level is the output, and bubbles burst into sparks at the surface.
#pragma once
#include "Xaza3D.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Right, 220, "CHAMPAGNE: SMALL BUBBLES ARE THE HIGH AIR, LARGE ONES THE MID AIR" };

struct Scene
{
    World w;
    struct Bub { float an, k, y, r, v; }; std::vector<Bub> bubs; juce::Random rnd { 75 }; float due[2] {}, lev = 0.0f;
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        lev = ease (lev, 0.45f + 0.5f * f.level(), f.dt, 0.3f); const float mid = ramp (p.engine.midNow.load(), 0.0f, 12.0f), high = ramp (p.engine.highNow.load(), 0.0f, 12.0f); w.begin (a, f, { .pitch = 0.20f, .yaw = 0.0f, .sway = 0.5f, .lift = 0.05f }); const float low = -w.ay * 0.82f, bot = low + 0.62f, H = juce::jmin (2.3f, w.ay * 1.18f); w.base (low, 0.55f); auto half = [&] (float u) { return 0.47f * std::pow (unit (u), 0.36f) * (1.0f - 0.14f * u * u); };
        const float top = 0.92f * lev, sy = bot + H * top; std::vector<Pt> in, out; for (int i = 0; i <= 16; ++i) { const float u = top * (float) i / 16.0f; in.push_back ({ juce::jmax (0.0f, half (u) - 0.025f), H * u }); } for (int i = 0; i <= 20; ++i) { const float u = (float) i / 20.0f; out.push_back ({ half (u), H * u }); } const float am[] = { mid, high };
        for (int k = 0; k < 2; ++k) { due[k] += f.live ? am[k] * f.dt * (k == 0 ? 22.0f : 70.0f) * (0.3f + f.level()) : 0.0f; while (due[k] > 1.0f) { due[k] -= 1.0f; if (bubs.size() < 260) bubs.push_back ({ rnd.nextFloat() * tau, std::sqrt (rnd.nextFloat()), 0.04f, k == 0 ? 0.030f + 0.030f * rnd.nextFloat() : 0.010f + 0.012f * rnd.nextFloat(), 0.45f + 0.5f * rnd.nextFloat() }); } }
        for (auto& b : bubs) { b.y += b.v * f.dt; b.v += 0.6f * f.dt; const float r = 0.88f * half (b.y / H) * b.k, y = bot + b.y; const V c { r * std::sin (b.an) + 0.012f * std::sin (b.y * 14.0f), y, r * std::cos (b.an) }; if (y < sy) { w.set (mix (serA, juce::Colours::white, 0.75f), 1.0f, 0.35f); w.ball (c, b.r); } else { const float t = (y - sy) / 0.5f; w.set (scr::green, 0.5f, 0.8f); w.ball (c, b.r * 0.5f * (1.0f - unit (t)) + 0.003f); } } std::erase_if (bubs, [&] (const Bub& b) { return bot + b.y > sy + 0.5f; });
        w.set (mix (serA, scr::text, 0.15f).withAlpha (0.62f), 1.0f, 0.25f); w.lathe ({ 0, bot, 0 }, in, 34); w.set (mix (serA, juce::Colours::white, 0.55f).withAlpha (0.75f), 0.8f, 0.3f); w.plate ({ 0, sy, 0 }, { 0, 1, 0 }, half (top) - 0.025f, 34); w.flare ({ 0, bot + H * top * 0.5f, 0 }, 0.9f, serA.withAlpha (0.10f + 0.25f * f.level())); w.set (scr::text.withAlpha (0.14f), 1.0f); w.lathe ({ 0, bot, 0 }, out, 34); w.set (mix (scr::text, scr::panel, 0.15f), 1.0f); w.torus ({ 0, bot + H, 0 }, half (1.0f), 0.010f, 40, 6); w.set (mix (scr::text, scr::panel, 0.25f).withAlpha (0.75f), 1.0f); w.lathe ({ 0, low, 0 }, { { 0.42f, 0.0f }, { 0.40f, 0.025f }, { 0.08f, 0.07f }, { 0.030f, 0.16f }, { 0.028f, 0.50f }, { 0.07f, 0.62f } }, 30); w.end (g);
        words (g, "MID " + juce::String (p.engine.midNow.load(), 1) + "   HIGH " + juce::String (p.engine.highNow.load(), 1), Rect (a.getWidth(), 14).withCentre ({ a.getCentreX(), a.getBottom() - 10.0f }), 12.0f, scr::text);
    }
};
} // namespace xazaui
