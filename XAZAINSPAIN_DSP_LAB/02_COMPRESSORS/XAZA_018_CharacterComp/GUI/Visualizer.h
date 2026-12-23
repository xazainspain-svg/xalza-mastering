// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// The character shows itself: mouth = output level, brows = gain reduction, blush = harmonics added, blink = onsets.
#pragma once
#include "Xaza3D.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 150, "IT SINGS WITH THE OUTPUT AND FROWNS WITH THE REDUCTION" };

struct Scene
{
    World w;
    float mouth = 0.0f, brow = 0.0f, blush = 0.0f;
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        mouth = ease (mouth, f.level(), f.dt, 0.04f); brow = ease (brow, ramp (-p.meters().gainReductionDb.load(), 0.0f, 12.0f), f.dt, 0.06f); blush = ease (blush, ramp (f.addDb, -60.0f, -20.0f), f.dt, 0.15f); w.begin (a, f, { .pitch = 0.14f, .yaw = 0.0f, .sway = 0.10f }); w.base (-1.05f, 0.3f); const float open = f.hit > 0.7f ? 0.15f : 1.0f;
        for (float s : { -1.0f, 1.0f })
        {
            const V e { s * 2.35f, 0.06f, 0 }; w.flare ({ s * 3.4f, -0.35f, 0.2f }, 0.8f, scr::red.withAlpha (0.6f * blush)); w.set (scr::text, 0.8f); w.blob (e, { 0.56f, 0.56f * open, 0.5f }, 26, 15);
            if (open > 0.5f) { const V look = unitOf ({ f.balance * 1.6f + 0.25f * std::sin ((float) f.time * 0.9f), -0.10f, 1.0f }); w.set (scr::green, 0.8f); w.ball (e + look * 0.32f, 0.265f); w.set (scr::background.darker (0.6f), 1.0f); w.ball (e + look * 0.47f, 0.155f); }
            w.push(); w.move ({ e.x, 0.78f - 0.16f * brow, 0.30f }); w.rotZ (s * (0.12f - 0.55f * brow)); w.set (scr::green, 0.6f); w.box ({}, { 0.68f, 0.09f, 0.13f }, 0.06f); w.pop();
        }
        const float mw = 0.75f + 0.35f * mouth, mh = 0.06f + 0.62f * mouth; std::vector<V> lip; for (int i = 0; i < 64; ++i) { const float an = tau * (float) i / 64.0f; const auto k = (size_t) (i * 6); lip.push_back ({ mw * std::cos (an), -0.22f + mh * std::sin (an) + 0.16f * f.outL[k], 0.25f - 0.12f * std::cos (an) * std::cos (an) }); } w.set (scr::green, 0.9f); w.tube (lip, 0.085f, 10, true);
        w.push(); w.move ({ 0, -0.22f, 0 }); w.scale ({ mw, mh, 1 }); w.set (scr::background.darker (0.7f), 0.0f); w.plate ({ 0, 0, -0.10f }, { 0, 0, 1 }, 1.0f, 36); w.pop(); if (mouth > 0.12f) { w.set (scr::red, 0.6f); w.blob ({ 0, -0.24f - mh * 0.62f, 0.10f }, { mw * 0.55f, mh * 0.42f, 0.20f }, 20, 11); w.set (scr::text, 0.8f); for (int k = -2; k <= 2; ++k) w.box ({ (float) k * mw * 0.235f, -0.22f + mh * (0.80f - 0.055f * (float) (k * k)), 0.10f }, { mw * 0.105f, mh * 0.17f, 0.05f }, 0.02f); }
        w.end (g);
    }
};
} // namespace xazaui
