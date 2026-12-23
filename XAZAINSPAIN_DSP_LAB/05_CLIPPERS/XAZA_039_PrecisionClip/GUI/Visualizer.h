// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Storage scope with depth: older traces recede, and the piece the clipper removes rises as a wall.
#pragma once
#include "Xaza3D.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 170, "PHOSPHOR: *INPUT* OVER THE *OUTPUT*; WHAT IS CUT OFF STANDS OUT" };

struct Scene
{
    World w;
    static std::vector<Colour> keys() { return { scr::red, scr::green }; }
    std::vector<std::array<float, 128>> old; float scale = 1.0f;
    void draw (Graphics& g, Rect a, const Frame& f, auto&)
    {
        float top = 0.05f; for (int i = 0; i < Frame::waveN; ++i) top = juce::jmax (top, std::abs (f.inL[(size_t) i]), std::abs (f.outL[(size_t) i])); scale = ease (scale, 1.0f / top, f.dt, top * scale > 1.0f ? 0.01f : 0.4f); w.begin (a, f, { .pitch = 0.34f, .yaw = 0.0f, .sway = 0.06f }); w.fog = 0.28f; const float X = w.ax * 0.94f; auto hgt = [&] (float v) { return 0.70f * juce::jlimit (-1.1f, 1.1f, v * scale) - 0.12f; };
        for (int k = 0; k <= 16; ++k) { const float x = X * ((float) k / 8.0f - 1.0f); w.hair ({ x, -0.95f, 0.3f }, { x, -0.95f, -2.3f }, 1.0f, scr::green.withAlpha (0.22f)); } for (int k = 0; k <= 6; ++k) w.hair ({ -X, -0.95f, 0.3f - 0.433f * (float) k }, { X, -0.95f, 0.3f - 0.433f * (float) k }, 1.0f, scr::green.withAlpha (0.22f));
        std::array<float, 128> now; for (size_t i = 0; i < 128; ++i) now[i] = f.outL[i * 4] * scale; if (f.live || old.size() < 2) old.insert (old.begin(), now); if (old.size() > 14) old.pop_back();
        w.set (scr::green, 0.7f, 0.25f); if (old.size() > 1) w.mesh (128, (int) old.size(), [&] (int i, int j) { return V { X * ((float) i / 63.5f - 1.0f), 0.70f * juce::jlimit (-1.1f, 1.1f, old[(size_t) j][(size_t) i]) - 0.12f, -0.15f * (float) j }; }, [&] (int, int j) { return mix (scr::green, scr::panel, 0.30f + 0.045f * (float) j); });
        std::vector<V> in, out; for (int i = 0; i < Frame::waveN; i += 2) { const float x = X * (2.0f * (float) i / (float) (Frame::waveN - 1) - 1.0f), u = f.inL[(size_t) i], v = f.outL[(size_t) i]; in.push_back ({ x, hgt (u), 0.06f }); out.push_back ({ x, hgt (v), 0.03f }); if (std::abs (u) > std::abs (v) * 1.01f + 0.002f) { w.set (scr::red, 0.4f, 0.35f); w.box ({ x, (hgt (u) + hgt (v)) * 0.5f, 0.0f }, { X / 256.0f, std::abs (hgt (u) - hgt (v)) * 0.5f, 0.09f }); } }
        w.wire (out, 6.0f, scr::green.withAlpha (0.25f)); w.set (mix (scr::green, scr::text, 0.4f), 0.8f, 0.5f); w.tube (out, 0.024f, 6); w.wire (in, 1.4f, scr::red); w.end (g);
    }
};
} // namespace xazaui
