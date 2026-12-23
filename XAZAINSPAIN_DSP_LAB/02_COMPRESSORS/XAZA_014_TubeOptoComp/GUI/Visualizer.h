// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Glass valve: the filament follows the gain reduction at once, the plate keeps glowing with the memory of the opto cell.
#pragma once
#include "Xaza3D.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Left, 210, "THE HEAT OF THE CELL: BRIGHT = REDUCTION, EMBERS = MEMORY" };

struct Scene
{
    World w;
    float now = 0.0f, mem = 0.0f;
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        now = ease (now, ramp (-p.meters().gainReductionDb.load(), 0.0f, 10.0f), f.dt, 0.05f); mem = ease (mem, unit (p.meters().memory.load()), f.dt, 0.1f); w.begin (a, f, { .pitch = 0.20f, .yaw = 0.3f, .sway = 0.4f }); w.base (-1.62f, 0.5f); const float y0 = -1.15f;
        w.set (mix (mix (scr::panelEdge, scr::text, 0.30f), scr::red, mem), 0.7f, 0.55f * mem); for (float s : { -1.0f, 1.0f }) { w.box ({ s * 0.38f, y0 + 0.95f, 0 }, { 0.03f, 0.62f, 0.24f }, 0.02f); w.box ({ 0, y0 + 0.95f, s * 0.26f }, { 0.36f, 0.62f, 0.015f }); } w.set (mix (scr::panelEdge, scr::text, 0.5f), 0.9f); for (float y : { 0.28f, 1.62f }) w.box ({ 0, y0 + y, 0 }, { 0.46f, 0.025f, 0.32f }, 0.01f);
        for (int k = 0; k < 2; ++k) for (int i = 0; i < 9; ++i) { const float y = y0 + 0.42f + 0.13f * (float) i; w.wire ({ { -0.42f, y, k ? 0.30f : -0.30f }, { 0.42f, y, k ? 0.30f : -0.30f } }, 1.0f, scr::text.withAlpha (0.35f)); }
        std::vector<V> t; for (int i = 0; i <= 90; ++i) { const float u = (float) i / 90.0f; t.push_back ({ 0.17f * std::sin (u * 44.0f), y0 + 0.30f + 1.42f * u, 0.17f * std::cos (u * 44.0f) + 0.34f }); } w.set (mix (scr::green, juce::Colours::white, 0.7f * now), 0.4f, 0.35f + 0.65f * now); w.tube (t, 0.022f, 6);
        w.flare ({ 0, y0 + 1.0f, 0.4f }, 0.6f + 0.9f * now, scr::green.withAlpha (0.12f + 0.55f * now)); w.flare ({ 0, y0 + 0.9f, 0 }, 1.0f, scr::red.withAlpha (0.45f * mem));
        w.set (scr::text.withAlpha (0.13f), 1.0f); w.lathe ({ 0, y0, 0 }, { { 0.60f, 0.0f }, { 0.68f, 0.12f }, { 0.70f, 0.5f }, { 0.70f, 1.45f }, { 0.66f, 1.72f }, { 0.52f, 1.95f }, { 0.28f, 2.10f }, { 0.10f, 2.18f }, { 0.07f, 2.34f }, { 0.0f, 2.40f } }, 32);
        w.set (mix (scr::panelEdge, scr::text, 0.15f), 0.6f); w.lathe ({ 0, y0, 0 }, { { 0.0f, 0.03f }, { 0.66f, 0.03f }, { 0.72f, -0.02f }, { 0.72f, -0.22f }, { 0.60f, -0.28f }, { 0.0f, -0.28f } }, 32); w.set (mix (scr::text, scr::green, 0.3f), 1.0f); for (int k = 0; k < 8; ++k) { const float an = tau * (float) k / 8.0f; w.rod ({ 0.46f * std::sin (an), y0 - 0.27f, 0.46f * std::cos (an) }, { 0.46f * std::sin (an), y0 - 0.46f, 0.46f * std::cos (an) }, 0.035f); }
        w.end (g); words (g, "MEMORY " + juce::String (juce::roundToInt (mem * 100)) + " %", Rect (120, 14).withCentre ({ a.getCentreX(), a.getBottom() - 9 }), 10.5f, scr::dim);
    }
};
} // namespace xazaui
