// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Bulb and photocell: brighter bulb = more reduction; the cell below keeps the slow part of the release.
#pragma once
#include "Xaza3D.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Right, 230, "THE LAMP DRIVES THE CELL; THE CELL TURNS THE LEVEL DOWN" };

struct Scene
{
    World w;
    float lamp = 0.0f, cell = 0.0f;
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        lamp = ease (lamp, ramp (-p.meters().gainReductionDb.load(), 0.0f, 12.0f), f.dt, 0.04f); cell = ease (cell, lamp, f.dt, lamp > cell ? 0.1f : 1.4f); w.begin (a, f, { .pitch = 0.30f, .yaw = 0.0f, .sway = 0.35f }); w.base (-1.5f, 0.4f); const float y = 0.62f, h = juce::jmin (1.0f, w.ay * 0.6f);
        w.set (mix (scr::panelEdge, scr::text, 0.65f), 1.0f); for (int k = 0; k < 5; ++k) w.torus ({ 0, y + 0.62f + 0.085f * (float) k, 0 }, 0.23f, 0.045f, 26, 8); w.rod ({ 0, y + 0.55f, 0 }, { 0, y + 1.0f, 0 }, 0.23f); w.set (scr::panelEdge, 0.4f); w.rod ({ 0, y + 1.0f, 0 }, { 0, h + 1.6f, 0 }, 0.04f);
        std::vector<V> t; for (int i = 0; i <= 60; ++i) { const float u = (float) i / 60.0f, an = u * 60.0f; t.push_back ({ 0.44f * (u - 0.5f), y + 0.02f + 0.05f * std::cos (an), 0.05f * std::sin (an) }); } w.set (mix (scr::red, juce::Colours::white, lamp), 0.2f, 0.4f + 0.6f * lamp); w.tube (t, 0.014f, 5); for (float s : { -1.0f, 1.0f }) w.hair ({ s * 0.22f, y + 0.02f, 0 }, { s * 0.08f, y + 0.6f, 0 }, 1.6f, scr::text);
        w.flare ({ 0, y, 0.1f }, 0.5f + 1.1f * lamp, serA.withAlpha (0.10f + 0.75f * lamp)); w.set (mix (scr::text, serA, lamp).withAlpha (0.16f + 0.16f * lamp), 1.0f, 0.5f * lamp); w.lathe ({ 0, y, 0 }, { { 0.0f, -0.52f }, { 0.20f, -0.48f }, { 0.38f, -0.35f }, { 0.50f, -0.12f }, { 0.50f, 0.08f }, { 0.42f, 0.28f }, { 0.28f, 0.48f }, { 0.22f, 0.62f } }, 30);
        w.set (serA.withAlpha (0.30f * lamp), 0.0f, 1.0f); w.lathe ({ 0, 0, 0 }, { { 0.18f, y - 0.52f }, { 0.44f, -0.6f }, { 0.70f, -1.24f } }, 30);
        w.set (mix (scr::panelEdge, scr::text, 0.35f), 0.8f); w.lathe ({ 0, -1.5f, 0 }, { { 0.86f, 0.0f }, { 0.86f, 0.18f }, { 0.76f, 0.24f }, { 0.72f, 0.18f } }, 34); w.set (mix (scr::background, scr::green, 0.18f + 0.82f * cell), 0.6f, 0.5f * cell); w.rod ({ 0, -1.5f, 0 }, { 0, -1.30f, 0 }, 0.73f); std::vector<V> z; for (int k = 0; k < 10; ++k) { const float x = -0.54f + 0.12f * (float) k, d = 0.72f * std::sqrt (juce::jmax (0.0f, 0.42f - x * x)); z.push_back ({ x, -1.285f, k % 2 ? -d : d }); } w.set (scr::background, 0.8f); w.tube (z, 0.022f, 5);
        w.end (g); words (g, "CELL " + juce::String (juce::roundToInt (cell * 100.0f)) + " %", Rect (120, 14).withCentre ({ a.getCentreX(), a.getBottom() - 12.0f }), 11.0f, scr::dim);
    }
};
} // namespace xazaui
