// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Phase portraits: input drives x, output drives y. A straight diagonal means no rotation, an ellipse shows the phase shift of that region.
#pragma once
#include "XazaVisual.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 170, "INPUT AGAINST OUTPUT IN FOUR REGIONS: A LINE IS IN PHASE, A RING IS TURNED" };

struct Scene
{
    void draw (Graphics& g, Rect a, const Frame& f, auto&)
    {
        const float hz[] = { 90.0f, 400.0f, 1600.0f, 6000.0f }; const char* names[] = { "90", "400", "1.6k", "6k" };
        const float w = a.getWidth() / 4.0f, r = juce::jmin (w * 0.5f, a.getHeight() * 0.5f - 12.0f) * 0.86f;
        for (int k = 0; k < 4; ++k)
        {
            const Pt c (a.getX() + w * ((float) k + 0.5f), a.getCentreY() + 9.0f);
            ring (g, c, r, 1.0f, scr::panelEdge); line (g, c.translated (-r * 0.7f, r * 0.7f), c.translated (r * 0.7f, -r * 0.7f), 1.0f, scr::panelEdge);
            const float w0 = tau * hz[k] / 24000.0f, al = std::sin (w0) / 2.4f, cw = std::cos (w0); float s[2][2] {}, peak = 1.0e-5f; std::vector<Pt> q;
            for (int i = 0; i < Frame::waveN; ++i)
            {
                float y[2]; const float v[2] = { f.inL[(size_t) i], f.outL[(size_t) i] };
                for (int n = 0; n < 2; ++n) { y[n] = (al * v[n] + s[n][0]) / (1 + al); s[n][0] = 2 * cw * y[n] + s[n][1]; s[n][1] = -al * v[n] - (1 - al) * y[n]; }
                if (i > 120) { q.push_back ({ y[0], y[1] }); peak = juce::jmax (peak, std::abs (y[0]), std::abs (y[1])); }
            }
            const float z = r * 0.92f * juce::jmin (1.0f / peak, 60.0f); const auto col = hue (k); const int n = (int) q.size();
            for (int part = 0; part < 4; ++part)
                ink (g, trace (n / 4 + (part < 3 ? 1 : 0), [&] (int i) { const auto v = q[(size_t) (part * (n / 4) + i)]; return Pt (c.x + v.x * z, c.y - v.y * z); }), 1.0f + 0.4f * (float) part, col.withAlpha (0.2f + 0.26f * (float) part));
            words (g, juce::String (names[k]) + " Hz", Rect (60, 12).withCentre ({ c.x + r * 0.95f, c.y + r * 0.92f }), 10.0f, col);
        }
    }
};
} // namespace xazaui
