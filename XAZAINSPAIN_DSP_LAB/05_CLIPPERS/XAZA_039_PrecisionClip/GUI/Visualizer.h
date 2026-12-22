// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Storage scope: traces stay on the phosphor for a moment, and the piece the clipper removes is filled in.
#pragma once
#include "XazaVisual.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 170, "PHOSPHOR: *INPUT* OVER THE *OUTPUT*; WHAT IS CUT OFF GLOWS" };

struct Scene
{
    static std::vector<Colour> keys() { return { scr::red, scr::green }; }
    std::vector<Path> old;
    void draw (Graphics& g, Rect a, const Frame& f, auto&)
    {
        const float cy = a.getCentreY() + 5.0f, h = a.getHeight() * 0.42f; float top = 0.05f; for (int i = 0; i < Frame::waveN; ++i) top = juce::jmax (top, std::abs (f.inL[(size_t) i]), std::abs (f.outL[(size_t) i])); scale = ease (scale, 1.0f / top, f.dt, top * scale > 1.0f ? 0.01f : 0.4f); auto at = [&] (const auto& w, int i) { return Pt (a.getX() + a.getWidth() * (float) i / (float) (Frame::waveN - 1), cy - h * juce::jlimit (-1.1f, 1.1f, w[(size_t) i] * scale)); };
        for (int k = 0; k <= 10; ++k) line (g, { a.getX() + a.getWidth() * (float) k / 10.0f, a.getY() + 14.0f }, { a.getX() + a.getWidth() * (float) k / 10.0f, a.getBottom() }, 0.7f, scr::green.withAlpha (0.13f)); for (int k = -2; k <= 2; ++k) line (g, { a.getX(), cy + h * 0.5f * (float) k }, { a.getRight(), cy + h * 0.5f * (float) k }, k == 0 ? 1.0f : 0.7f, scr::green.withAlpha (k == 0 ? 0.3f : 0.13f));
        Path cut; for (int i = 0; i < Frame::waveN; ++i) { const float u = f.inL[(size_t) i], v = f.outL[(size_t) i]; if (std::abs (u) > std::abs (v) * 1.01f + 0.002f) { const auto x = at (f.inL, i), y = at (f.outL, i); cut.addRectangle (x.x - 1.2f, juce::jmin (x.y, y.y), 2.4f, std::abs (x.y - y.y)); } } fill (g, cut, scr::red.withAlpha (0.38f)); ink (g, trace (Frame::waveN, [&] (int i) { return at (f.inL, i); }), 1.0f, scr::red.withAlpha (0.8f));
        for (size_t k = 0; k < old.size(); ++k) ink (g, old[k], 1.0f, scr::green.withAlpha (0.10f * (float) (k + 1) / (float) old.size() * 2.0f)); auto now = trace (Frame::waveN, [&] (int i) { return at (f.outL, i); }); ink (g, now, 5.0f, scr::green.withAlpha (0.2f)); ink (g, now, 1.8f, scr::green); old.push_back (now); if (old.size() > 4) old.erase (old.begin());
    }
    float scale = 1.0f;
};
} // namespace xazaui
