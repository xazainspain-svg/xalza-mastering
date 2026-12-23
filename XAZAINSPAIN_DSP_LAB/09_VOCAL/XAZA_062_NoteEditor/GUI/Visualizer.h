// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Two notes per second are written from the detected pitch; note size is loudness. Coloured heads are the strongest partials the plugin adds.
#pragma once
#include "Xaza3D.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 150, "YOUR VOICE WRITTEN ON THE STAVE; THE HARMONY FOLLOWS IN COLOUR" };

struct Scene
{
    World w;
    struct Note { float midi, level; bool sharp; float add; }; std::vector<Note> notes; float voiceHz = 0.0f, due = 0.0f;
    void listen (const std::vector<float>& i, const std::vector<float>&, double rate) { voiceHz = pitchOf (i, rate); }
    void draw (Graphics& g, Rect a, const Frame& f, auto&)
    {
        w.begin (a, f, { .pitch = 0.30f, .yaw = 0.0f, .sway = 0.08f, .lift = 0.05f, .size = 0.90f }); w.base (-0.92f, 0.45f); const float gap = 0.19f, y0 = -0.22f, X = w.ax * 1.02f, x0 = -X + 1.15f, step1 = 0.72f; w.set (mix (scr::text, scr::panel, 0.25f), 0.9f); for (int k = 0; k < 5; ++k) { std::vector<V> q; for (int i = 0; i <= 40; ++i) { const float u = (float) i / 40.0f; q.push_back ({ X * (2.0f * u - 1.0f), y0 + gap * (float) k + 0.012f * f.level() * std::sin (u * 30.0f + (float) f.time * 20.0f + (float) k), 0.10f * std::sin (u * 7.0f + (float) f.time * 0.7f) }); } w.tube (q, 0.013f, 5); }
        { Path cl; cl.startNewSubPath (0.05f, 0.12f); cl.cubicTo (-0.17f, 0.22f, 0.0f, 0.46f, 0.19f, 0.28f); cl.cubicTo (0.34f, 0.06f, -0.17f, -0.14f, -0.24f, 0.24f); cl.cubicTo (-0.28f, 0.56f, 0.24f, 0.72f, 0.13f, 1.06f); cl.cubicTo (0.02f, 1.20f, -0.05f, 0.88f, 0.0f, 0.62f); cl.lineTo (0.11f, -0.18f); cl.quadraticTo (0.04f, -0.36f, -0.07f, -0.22f); std::vector<V> q; const float n = cl.getLength(); for (int i = 0; i <= 70; ++i) { const auto c = cl.getPointAlongPath (n * (float) i / 70.0f); q.push_back ({ -X + 0.42f + c.x, y0 + c.y, 0.10f }); } w.set (scr::green, 0.9f); w.tube (q, 0.036f, 8); w.ball (q.back(), 0.06f); }
        due += f.dt; const int room = juce::jmax (1, (int) ((X - x0 - 0.2f) / step1)); if (due > 0.5f && f.live && voiceHz > 0.0f) { due = 0.0f; int b = 6; for (int i = 6; i < 40; ++i) if (f.add[(size_t) i] > f.add[(size_t) b]) b = i; const float add = f.add[(size_t) b] > 0.12f ? 69.0f + 12.0f * std::log2 (Frame::hz ((float) b) / 440.0f) : 0.0f, m = 69.0f + 12.0f * std::log2 (voiceHz / 440.0f); static const bool blk[] = { false, true, false, true, false, false, true, false, true, false, true, false }; notes.push_back ({ m, f.level(), blk[(juce::roundToInt (m) % 12 + 12) % 12], add }); while ((int) notes.size() > room) notes.erase (notes.begin()); }
        auto Y = [&] (float midi) { static const int step[] = { 0, 0, 1, 1, 2, 3, 3, 4, 4, 5, 5, 6 }; int n = juce::roundToInt (midi); while (n < 57) n += 12; while (n > 84) n -= 12; const int deg = 7 * (n / 12 - 5) + step[n % 12]; return y0 - gap + gap * 0.5f * (float) deg; }; auto head = [&] (V c, float s) { w.push(); w.move (c); w.rotZ (0.35f); w.blob ({}, { 0.145f * s, 0.098f * s, 0.10f * s }, 18, 11); w.pop(); };
        for (size_t i = 0; i < notes.size(); ++i) { const auto& n = notes[i]; const bool fresh = i + 1 == notes.size(); const float x = x0 + step1 * (float) i, y = Y (n.midi), s = 0.85f + 0.4f * n.level, pop1 = fresh ? 1.0f + 0.5f * std::exp (-due * 9.0f) : 1.0f; const auto ink1 = fresh ? scr::green : mix (scr::text, scr::panel, 0.1f); if (n.add > 0.0f) { const float ya = Y (n.add); w.set (hue ((int) i), 0.9f, 0.15f); head ({ x, ya, 0.05f }, 0.95f); w.set (ink1, 0.6f); w.rod ({ x + 0.12f, y, 0.02f }, { x + 0.12f, ya, 0.02f }, 0.014f); } w.set (mix (scr::text, scr::panel, 0.25f), 0.8f); for (float ly = y0 - gap; ly >= y - 0.02f; ly -= gap) w.rod ({ x - 0.24f, ly, 0 }, { x + 0.24f, ly, 0 }, 0.013f); w.set (ink1, 1.0f, fresh ? 0.25f : 0.0f); head ({ x, y, 0.05f }, s * pop1); const float up = y < y0 + 2 * gap ? 1.0f : -1.0f; w.rod ({ x + up * 0.125f * s, y, 0.03f }, { x + up * 0.125f * s, y + up * 0.62f, 0.03f }, 0.017f); if (n.sharp) { w.push(); w.move ({ x - 0.30f, y, 0.05f }); w.letters ("#", 0.26f, 0.05f); w.pop(); } }
        w.end (g); if (notes.empty()) words (g, "SING TO WRITE THE FIRST NOTE", Rect (320, 20).withCentre ({ a.getCentreX(), a.getBottom() - 14.0f }), 12.0f, scr::text);
    }
};
} // namespace xazaui
