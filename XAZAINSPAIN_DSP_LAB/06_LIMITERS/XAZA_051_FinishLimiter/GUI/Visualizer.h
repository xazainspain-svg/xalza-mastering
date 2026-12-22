// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Chequered cloth: ripples travel from the pole with the output envelope. On the right, the last seconds as a photo finish at the ceiling.
#pragma once
#include "XazaVisual.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 160, "THE FLAG WAVES WITH THE OUTPUT, THE LAP TIMES ARE THE LAST PEAKS" };

struct Scene
{
    double t = 0.0;
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        t += f.dt * (1.5 + 5.0 * f.level()); const int nx = 26, ny = 8; const float w = a.getWidth() * 0.50f, h = a.getHeight() - 52.0f; const Pt o (a.getX() + 34.0f, a.getY() + 26.0f); auto at = [&] (int x, int y) { const float u = (float) x / (float) nx, v = (float) y / (float) ny, e = ramp (f.ago (0.6f * u).out, -48.0f, 0.0f), s = u * (0.22f + 0.78f * e); return Pt (o.x + w * u * (0.96f - 0.03f * s) + 5.0f * s * std::cos (u * 11.0f - (float) t * 2.0f), o.y + h * v + 19.0f * s * std::sin (u * 11.0f - (float) t * 2.0f + v * 0.7f)); };
        g.setColour (scr::text); g.fillRoundedRectangle (o.x - 9.0f, a.getY() + 16.0f, 6.0f, a.getHeight(), 3.0f); dot (g, { o.x - 6.0f, a.getY() + 16.0f }, 6.0f, scr::red); for (int y = 0; y < ny; ++y) for (int x = 0; x < nx; ++x) { Path q; const auto A = at (x, y), B = at (x + 1, y), C = at (x + 1, y + 1), D = at (x, y + 1); q.addQuadrilateral (A.x, A.y, B.x, B.y, C.x, C.y, D.x, D.y); const float sh = juce::jlimit (-0.35f, 0.35f, (B.y - A.y) * 0.05f); const auto base = (x + y) % 2 ? juce::Colour (0xfff4f4f0) : juce::Colour (0xff16181c); fill (g, q, sh > 0 ? mix (base, juce::Colours::black, sh) : mix (base, juce::Colours::white, -sh)); }
        const Rect r (o.x + w + 36.0f, a.getY() + 18.0f, a.getRight() - o.x - w - 46.0f, a.getHeight() - 26.0f); const int lanes = 7; for (int k = 0; k < lanes; ++k) { float best = -90.0f; for (int i = 0; i < 30; ++i) best = juce::jmax (best, f.past[(size_t) (Frame::histN - 1 - k * 30 - i)].out); const float y = r.getY() + r.getHeight() * ((float) k + 0.5f) / (float) lanes, x = r.getX() + (r.getWidth() - 60.0f) * ramp (best, -36.0f, 0.0f); line (g, { r.getX(), y }, { x, y }, 7.0f, k == 0 ? scr::red : scr::text.withAlpha (0.75f - 0.09f * (float) k)); words (g, best < -80.0f ? "-" : juce::String (best, 1), Rect (50, 12).withCentre ({ r.getRight() - 24.0f, y }), 11.0f, k == 0 ? scr::red : scr::dim); }
        const float cx = r.getX() + (r.getWidth() - 60.0f) * ramp (value (p, "ceiling"), -36.0f, 0.0f); for (int y = 0; y < (int) (r.getHeight() / 5.0f); ++y) for (int x = 0; x < 2; ++x) { g.setColour ((x + y) % 2 ? juce::Colour (0xfff4f4f0) : juce::Colour (0xff16181c)); g.fillRect (cx + 5.0f * (float) x, r.getY() + 5.0f * (float) y, 5.0f, 5.0f); }
    }
};
} // namespace xazaui
