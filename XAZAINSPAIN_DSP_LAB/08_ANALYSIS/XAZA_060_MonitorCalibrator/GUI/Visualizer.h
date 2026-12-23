// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Each ring leaves with the level of its moment and arrives later. The bars on the right are the correction: up where it adds, down where it cuts.
#pragma once
#include "Xaza3D.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 180, "THE ROOM: WAVES LEAVE THE SPEAKERS AND MEET AT THE CHAIR" };

struct Scene
{
    World w;
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        w.begin (a, f, { .pitch = 0.66f, .yaw = 0.0f, .sway = 0.08f, .size = 0.94f }); const float X = juce::jmin (w.ax * 0.95f, 5.6f), fl = -0.5f, D = 1.15f; w.base (fl - 0.05f, 0.0f); w.set (mix (scr::panel, scr::green, 0.16f), 0.4f); w.box ({ 0, fl - 0.03f, 0 }, { X, 0.03f, D }); w.set (mix (scr::panelEdge, scr::text, 0.30f), 0.3f); w.box ({ 0, fl + 0.28f, -D - 0.04f }, { X + 0.08f, 0.31f, 0.04f }); for (float s : { -1.0f, 1.0f }) w.box ({ s * (X + 0.04f), fl + 0.16f, 0 }, { 0.04f, 0.19f, D });
        const V src[] = { { -X + 0.55f, 0, -0.72f }, { -X + 0.55f, 0, 0.72f } }, ear { X * 0.06f, 0, 0 }; const float gap = 0.30f; for (int side = 0; side < 2; ++side) for (int k = 0; k < 16; ++k) { const float R = gap * ((float) k + std::fmod ((float) f.time * 2.6f, 1.0f)), v = ramp (f.ago (R / 3.2f).out, -48.0f, 0.0f) * juce::jmax (0.0f, 1.0f - R / 4.6f); if (v < 0.02f) continue; std::vector<V> q; const V c = src[side]; auto flush = [&] { if (q.size() > 1) { w.set (side == 0 ? serA : serB, 0.7f, 0.25f + 0.4f * v); w.tube (q, 0.010f + 0.035f * v, 6); } q.clear(); }; for (int i = 0; i <= 48; ++i) { const float an = tau * 0.5f * (float) i / 48.0f; const V o { c.x + R * std::sin (an), fl + 0.02f + 0.05f * v, c.z + R * std::cos (an) }; if (std::abs (o.z) < D - 0.04f && o.x < X * 0.30f) q.push_back (o); else flush(); } flush(); }
        for (int side = 0; side < 2; ++side) { w.push(); w.move ({ src[side].x - 0.10f, fl, src[side].z }); w.rotY (side == 0 ? -0.35f : 0.35f); w.set (side == 0 ? serA : serB, 0.5f); w.box ({ 0, 0.34f, 0 }, { 0.16f, 0.34f, 0.18f }, 0.03f); w.set (scr::background, 0.8f); w.rod ({ 0.15f, 0.24f, 0 }, { 0.175f, 0.24f, 0 }, 0.13f); w.rod ({ 0.15f, 0.52f, 0 }, { 0.175f, 0.52f, 0 }, 0.06f); w.pop(); w.hair ({ src[side].x, fl + 0.02f, src[side].z }, { ear.x, fl + 0.02f, 0 }, 1.2f, scr::dim); }
        w.set (mix (scr::red, scr::panel, 0.3f), 0.3f); w.box ({ ear.x + 0.08f, fl + 0.20f, 0 }, { 0.20f, 0.05f, 0.22f }, 0.03f); w.box ({ ear.x + 0.30f, fl + 0.46f, 0 }, { 0.05f, 0.30f, 0.22f }, 0.03f); for (float x : { -0.08f, 0.24f }) for (float z : { -0.17f, 0.17f }) w.rod ({ ear.x + x, fl, z }, { ear.x + x, fl + 0.18f, z }, 0.022f); w.set (mix (scr::text, scr::panel, 0.2f), 0.4f); w.blob ({ ear.x + 0.14f, fl + 0.44f, 0 }, { 0.12f, 0.22f, 0.17f }, 16, 9); w.ball ({ ear.x + 0.12f, fl + 0.77f, 0 }, 0.13f); w.rod ({ ear.x, fl + 0.76f, 0 }, { ear.x - 0.06f, fl + 0.75f, 0 }, 0.035f, 0.01f);
        const bool on = value (p, "enabled") > 0.5f; const float x0 = X * 0.36f, dx = (X * 0.95f - x0) / 48.0f; w.set (mix (scr::panelEdge, scr::text, 0.2f), 0.5f); w.box ({ x0 + dx * 24.0f, fl + 0.44f, 0 }, { dx * 24.6f, 0.012f, 0.16f }); for (int i = 0; i < 48; ++i) { const float h = 0.44f * juce::jlimit (-0.95f, 1.6f, (on ? f.gain[(size_t) i] : 0.0f) / 9.0f); w.set (h > 0 ? scr::green : scr::red, 0.5f, 0.15f); w.box ({ x0 + dx * ((float) i + 0.5f), fl + 0.44f + h * 0.5f, 0 }, { dx * 0.40f, juce::jmax (0.02f, std::abs (h) * 0.5f), 0.13f }); } w.end (g); w.label (g, { x0 + 0.6f, fl, 0.85f }, "CORRECTION", 11.0f, scr::text);
    }
};
} // namespace xazaui
