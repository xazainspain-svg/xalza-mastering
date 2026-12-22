// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Two drops in water. Their ring spacing differs by the detune, so the crossing pattern drifts at the beating rate; the mix sets their strength.
#pragma once
#include "XazaVisual.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Right, 220, "RIPPLES: TWO DETUNED COPIES OF YOUR VOICE CROSS LIKE WAVES" };

struct Scene
{
    juce::Image img; double pa = 0.0, pb = 0.0;
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        const auto s = p.settings(); const int W = 84, H = juce::jmax (8, (int) (84.0f * a.getHeight() / a.getWidth())); if (img.getWidth() != W || img.getHeight() != H) img = juce::Image (juce::Image::RGB, W, H, true); const float lev = 0.25f + 0.75f * f.level(), det = s.detuneCents / 30.0f, ka = 0.55f * (1.0f + 0.10f * det), kb = 0.55f * (1.0f - 0.10f * det), sep = 0.10f + 0.24f * s.width; pa += f.dt * 7.0 * (1.0 + 0.12 * det); pb += f.dt * 7.0 * (1.0 - 0.12 * det); const Pt A ((float) W * (0.5f - sep), (float) H * 0.36f), B ((float) W * (0.5f + sep), (float) H * 0.64f); const float dl = s.delayMs * 0.05f; float past[256]; for (int i = 0; i < 256; ++i) past[i] = ramp (f.ago ((float) i * 0.010f).out, -48.0f, -3.0f);
        { const juce::Image::BitmapData px (img, juce::Image::BitmapData::writeOnly); for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x) { const float da = std::hypot ((float) x - A.x, (float) y - A.y), db = std::hypot ((float) x - B.x, (float) y - B.y), va = past[juce::jmin (255, (int) da)], vb = past[juce::jmin (255, (int) db)], u = va * std::sin (da * ka - (float) pa), v = vb * std::sin (db * kb - (float) pb - dl), z = 0.5f * lev * (u + v); px.setPixelColour (x, y, mix (mix (scr::background, mix (serA, serB, da / (da + db + 0.01f)), 0.22f + 0.6f * juce::jmax (0.0f, z)), scr::text, ramp (z, 0.35f, 0.9f) * 0.8f)); } }
        g.setImageResamplingQuality (Graphics::highResamplingQuality); g.drawImage (img, a.expanded (6.0f)); const float kx = a.getWidth() / (float) W, ky = a.getHeight() / (float) H; for (int i = 0; i < 2; ++i) { const Pt c (a.getX() + kx * (i == 0 ? A.x : B.x), a.getY() + ky * (i == 0 ? A.y : B.y)); dot (g, c, 11.0f, scr::background); ring (g, c, 11.0f, 2.0f, i == 0 ? serA : serB); words (g, i == 0 ? "L" : "R", disc (c, 11.0f), 12.0f, scr::text); }
        g.setColour (scr::background.withAlpha (0.8f)); g.fillRoundedRectangle (Rect (130, 20).withCentre ({ a.getCentreX(), a.getBottom() - 14.0f }), 5.0f); words (g, juce::String::charToString ((juce::juce_wchar) 0x00b1) + juce::String (s.detuneCents, 1) + " CENTS", Rect (130, 20).withCentre ({ a.getCentreX(), a.getBottom() - 14.0f }), 13.0f, scr::text);
    }
};
} // namespace xazaui
