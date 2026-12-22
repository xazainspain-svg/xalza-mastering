// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Lava lamp made of metaballs, one per region of the output spectrum.
#pragma once
#include "XazaVisual.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Right, 210, "LAVA: DRIVE HEATS IT, MORPH CHANGES ITS SHAPE, LEVEL MAKES IT RISE" };

struct Scene
{
    float h[7] {}; double t = 0.0;
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        t += f.dt * (0.35 + 0.9 * f.level()); const float morph = unit (value (p, "morph") * 0.01f), heat = ramp (value (p, "drive"), 0.0f, 24.0f); const Rect v = a.reduced (a.getWidth() * 0.16f, 0.0f).withTrimmedTop (44.0f).withTrimmedBottom (34.0f); const float cell = 4.0f; const int nx = (int) (v.getWidth() / cell), ny = (int) (v.getHeight() / cell); Pt c[8]; float r[8];
        for (int k = 0; k < 7; ++k) { h[k] = ease (h[k], Frame::mean (f.out, Frame::hz (6.5f * (float) k), Frame::hz (6.5f * (float) k + 6.0f)), f.dt, 0.3f); const float s = 0.5f + 0.5f * std::sin ((float) t * (0.5f + 0.09f * (float) k) + 1.9f * (float) k); c[k] = { v.getCentreX() + v.getWidth() * 0.24f * std::sin ((float) t * 0.37f * (1.0f + 0.2f * (float) k) + 2.4f * (float) k), v.getBottom() - v.getHeight() * (0.08f + 0.84f * s * (0.35f + 0.65f * h[k])) }; r[k] = v.getWidth() * (0.09f + 0.13f * h[k]); }
        Path glass; glass.startNewSubPath (v.getX() + v.getWidth() * 0.2f, v.getY()); glass.lineTo (v.getRight() - v.getWidth() * 0.2f, v.getY()); glass.quadraticTo (v.getRight() + 6.0f, v.getCentreY(), v.getRight(), v.getBottom()); glass.lineTo (v.getX(), v.getBottom()); glass.quadraticTo (v.getX() - 6.0f, v.getCentreY(), v.getX() + v.getWidth() * 0.2f, v.getY()); glass.closeSubPath(); g.setGradientFill (juce::ColourGradient (scr::green.withAlpha (0.08f), 0, v.getY(), scr::red.withAlpha (0.18f + 0.3f * heat), 0, v.getBottom(), false)); g.fillPath (glass);
        { const Graphics::ScopedSaveState s (g); g.reduceClipRegion (glass); if (blob.getWidth() != nx || blob.getHeight() != ny) blob = juce::Image (juce::Image::ARGB, juce::jmax (1, nx), juce::jmax (1, ny), true); const juce::Image::BitmapData px (blob, juce::Image::BitmapData::writeOnly); const float pw = 1.0f + 1.4f * (1.0f - morph);
          for (int y = 0; y < ny; ++y) for (int x = 0; x < nx; ++x) { const float X = v.getX() + cell * (float) x, Y = v.getY() + cell * (float) y; float s2 = 0.0f; for (int k = 0; k < 7; ++k) { const float dx = X - c[k].x, dy = Y - c[k].y; s2 += std::pow (r[k] * r[k] / (dx * dx + dy * dy + 1.0f), pw); } s2 += std::pow (unit (1.0f - (v.getBottom() - Y) / (v.getHeight() * 0.10f)), 2.0f) * 1.6f; const float e = ramp (s2, 0.82f, 1.18f); px.setPixelColour (x, y, mix (mix (scr::red, serA, (float) y / (float) ny), juce::Colours::white, 0.35f * ramp (s2, 1.2f, 5.0f)).withAlpha (e)); }
          g.setImageResamplingQuality (Graphics::highResamplingQuality); g.drawImage (blob, Rect (v.getX(), v.getY(), cell * (float) nx, cell * (float) ny)); }
        ink (g, glass, 1.6f, scr::text.withAlpha (0.45f)); g.setColour (mix (scr::panelEdge, scr::text, 0.3f)); g.fillRoundedRectangle (v.getX() + v.getWidth() * 0.16f, v.getY() - 12.0f, v.getWidth() * 0.68f, 12.0f, 4.0f); Path b; b.addQuadrilateral (v.getX() - 2, v.getBottom(), v.getRight() + 2, v.getBottom(), v.getRight() - 12, v.getBottom() + 28, v.getX() + 12, v.getBottom() + 28); fill (g, b, mix (scr::panelEdge, scr::text, 0.3f));
    }
    juce::Image blob;
};
} // namespace xazaui
