// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Phase portraits in a glass box: input drives x, output drives y and time runs into the depth. A phase shift opens the ribbon into a spring.
#pragma once
#include "Xaza3D.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 170, "INPUT AGAINST OUTPUT IN FOUR REGIONS: A FLAT RIBBON IS IN PHASE, A SPRING IS TURNED" };

struct Scene
{
    World w;
    void draw (Graphics& g, Rect a, const Frame& f, auto&)
    {
        const float hz[] = { 90.0f, 400.0f, 1600.0f, 6000.0f }; const char* names[] = { "90", "400", "1.6k", "6k" }; w.begin (a, f, { .pitch = 0.26f, .yaw = 0.0f, .sway = 0.06f });
        for (int k = 0; k < 4; ++k)
        {
            const float w0 = tau * hz[k] / 24000.0f, al = std::sin (w0) / 2.4f, cw = std::cos (w0); float s[2][2] {}, peak = 1.0e-5f; std::vector<Pt> q;
            for (int i = 0; i < Frame::waveN; ++i)
            {
                float y[2]; const float v[2] = { f.inL[(size_t) i], f.outL[(size_t) i] };
                for (int n = 0; n < 2; ++n) { y[n] = (al * v[n] + s[n][0]) / (1 + al); s[n][0] = 2 * cw * y[n] + s[n][1]; s[n][1] = -al * v[n] - (1 - al) * y[n]; }
                if (i > 120) { if (k == 3 || i % 2 == 0) q.push_back ({ y[0], y[1] }); peak = juce::jmax (peak, std::abs (y[0]), std::abs (y[1])); }
            }
            if (k == 3) q.resize (200);
            w.push(); w.move ({ w.ax * (0.25f * (float) k - 0.375f) * 1.9f, -0.08f, 0.0f }); w.rotY (0.62f + 0.25f * std::sin ((float) f.time * 0.5f + (float) k)); const float z = 0.56f * juce::jmin (1.0f / peak, 60.0f), L = 1.25f; const auto edge = scr::text.withAlpha (0.35f);
            for (float x : { -0.62f, 0.62f }) for (float y : { -0.62f, 0.62f }) { w.hair ({ x, y, -L }, { x, y, L }, 1.0f, edge); w.hair ({ x, y * (x > 0 ? 1.0f : -1.0f), L }, { x > 0 ? x : -x, y, L }, 1.0f, edge); } for (float e : { -L, L }) { const std::vector<V> sq { { -0.62f, -0.62f, e }, { 0.62f, -0.62f, e }, { 0.62f, 0.62f, e }, { -0.62f, 0.62f, e } }; w.wire (sq, 1.0f, edge, true); }
            std::vector<V> t; for (size_t i = 0; i < q.size(); ++i) t.push_back ({ q[i].x * z, q[i].y * z, L * (1.0f - 2.0f * (float) i / (float) q.size()) }); w.set (hue (k), 0.7f, 0.15f); w.tube (t, 0.045f, 7); w.pop();
        }
        w.end (g); for (int k = 0; k < 4; ++k) w.label (g, { w.ax * (0.25f * (float) k - 0.375f) * 1.9f + 1.35f, -0.62f, 0.0f }, juce::String (names[k]) + " Hz", 11.0f, hue (k));
    }
};
} // namespace xazaui
