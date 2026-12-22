// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Two notes per second are written from the detected pitch; note size is loudness. Coloured heads are the strongest partials the plugin adds.
#pragma once
#include "XazaVisual.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 150, "YOUR VOICE WRITTEN ON THE STAVE; THE HARMONY FOLLOWS IN COLOUR" };

struct Scene
{
    struct Note { float midi, level; bool sharp; float add; }; std::vector<Note> notes; float hz = 0.0f, due = 0.0f, best = 0.0f;
    void listen (const std::vector<float>& i, const std::vector<float>&, double rate) { hz = pitchOf (i, rate); }
    void draw (Graphics& g, Rect a, const Frame& f, auto&)
    {
        const float gap = 11.0f, y0 = a.getCentreY() + 8.0f + 2.0f * gap, x0 = a.getX() + 70.0f; for (int k = 0; k < 5; ++k) line (g, { a.getX() + 6.0f, y0 - gap * (float) k }, { a.getRight() - 6.0f, y0 - gap * (float) k }, 1.1f, scr::text.withAlpha (0.6f)); { Path cl; cl.startNewSubPath (a.getX() + 34.0f, y0 - gap * 0.6f); cl.cubicTo (a.getX() + 22.0f, y0 - gap * 1.1f, a.getX() + 32.0f, y0 - gap * 2.3f, a.getX() + 43.0f, y0 - gap * 1.4f); cl.cubicTo (a.getX() + 52.0f, y0 - gap * 0.2f, a.getX() + 22.0f, y0 + gap * 0.9f, a.getX() + 18.0f, y0 - gap * 1.2f); cl.cubicTo (a.getX() + 16.0f, y0 - gap * 2.9f, a.getX() + 46.0f, y0 - gap * 3.6f, a.getX() + 39.0f, y0 - gap * 5.3f); cl.cubicTo (a.getX() + 33.0f, y0 - gap * 6.0f, a.getX() + 29.0f, y0 - gap * 4.4f, a.getX() + 32.0f, y0 - gap * 3.0f); cl.lineTo (a.getX() + 38.0f, y0 + gap * 1.0f); cl.quadraticTo (a.getX() + 34.0f, y0 + gap * 2.0f, a.getX() + 28.0f, y0 + gap * 1.2f); ink (g, cl, 2.4f, scr::text); }
        due += f.dt; const int room = (int) ((a.getRight() - x0 - 20.0f) / 40.0f); if (due > 0.5f && f.live && hz > 0.0f) { due = 0.0f; int b = 6; for (int i = 6; i < 40; ++i) if (f.add[(size_t) i] > f.add[(size_t) b]) b = i; const float add = f.add[(size_t) b] > 0.12f ? 69.0f + 12.0f * std::log2 (Frame::hz ((float) b) / 440.0f) : 0.0f; const float m = 69.0f + 12.0f * std::log2 (hz / 440.0f); static const bool blk[] = { false, true, false, true, false, false, true, false, true, false, true, false }; notes.push_back ({ m, f.level(), blk[(juce::roundToInt (m) % 12 + 12) % 12], add }); while ((int) notes.size() > room) notes.erase (notes.begin()); }
        auto Y = [&] (float midi) { static const int step[] = { 0, 0, 1, 1, 2, 3, 3, 4, 4, 5, 5, 6 }; int n = juce::roundToInt (midi); while (n < 57) n += 12; while (n > 84) n -= 12; const int deg = 7 * (n / 12 - 5) + step[n % 12]; return y0 + gap - gap * 0.5f * (float) deg; };
        for (size_t i = 0; i < notes.size(); ++i) { const auto& n = notes[i]; const float x = x0 + 40.0f * (float) i + 14.0f, y = Y (n.midi), s = 0.75f + 0.5f * n.level, fade = 0.45f + 0.55f * (float) (i + 1) / (float) notes.size(); if (n.add > 0.0f) { const float ya = Y (n.add); g.setColour (hue ((int) i).withAlpha (fade)); g.fillEllipse (Rect (12, 9).withCentre ({ x, ya })); line (g, { x + 5.5f, y }, { x + 5.5f, ya }, 1.4f, scr::text.withAlpha (fade)); } for (float ly = y0 + gap; ly <= y + 1.0f; ly += gap) line (g, { x - 11, ly }, { x + 11, ly }, 1.1f, scr::text.withAlpha (0.7f)); g.setColour (scr::text.withAlpha (fade)); g.fillEllipse (Rect (13.0f * s, 9.5f * s).withCentre ({ x, y })); const float up = y > y0 - 2 * gap ? -1.0f : 1.0f; line (g, { x - up * 5.5f * s, y }, { x - up * 5.5f * s, y + up * 32.0f }, 1.6f, scr::text.withAlpha (fade)); if (n.sharp) words (g, "#", Rect (12, 16).withCentre ({ x - 14.0f, y }), 14.0f, scr::text.withAlpha (fade)); }
        if (notes.empty()) words (g, "SING TO WRITE THE FIRST NOTE", Rect (320, 20).withCentre ({ a.getCentreX(), y0 + 2.6f * gap }), 12.0f, scr::dim);
    }
};
} // namespace xazaui
