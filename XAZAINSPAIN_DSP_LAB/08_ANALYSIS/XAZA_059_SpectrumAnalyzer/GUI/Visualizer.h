// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Scrolling spectrogram of the output painted in an image one column at a time.
#pragma once
#include "XazaVisual.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 170, "HEAT MAP: LOW NOTES BELOW, HIGH NOTES ABOVE, NOW AT THE RIGHT" };

struct Scene
{
    juce::Image img; double due = 0.0;
    void draw (Graphics& g, Rect a, const Frame& f, auto&)
    {
        const Rect r = a.withTrimmedTop (18.0f).withTrimmedRight (46.0f); const int W = 240, H = 96; if (! img.isValid()) { img = juce::Image (juce::Image::RGB, W, H, true); Graphics gi (img); gi.fillAll (scr::background); } due += f.dt * 30.0; const int n = juce::jmin (8, (int) due); due -= n; if (n > 0) { img.moveImageSection (0, 0, n, 0, W - n, H); for (int y = 0; y < H; ++y) { const float v = std::pow (Frame::at (f.out, 47.0f * (1.0f - (float) y / (float) (H - 1))), 1.35f); const auto col = v < 0.33f ? mix (scr::background, serC, v * 3.0f) : v < 0.66f ? mix (serC, scr::red, (v - 0.33f) * 3.0f) : mix (scr::red, serA, unit ((v - 0.66f) * 3.0f)); for (int x = W - n; x < W; ++x) img.setPixelAt (x, y, col); } }
        g.setImageResamplingQuality (Graphics::highResamplingQuality); g.drawImage (img, r); for (float hz : { 50.0f, 100.0f, 250.0f, 500.0f, 1000.0f, 2500.0f, 5000.0f, 10000.0f }) { const float y = r.getBottom() - r.getHeight() * Frame::bandAt (hz) / 47.0f; line (g, { r.getRight(), y }, { r.getRight() + 5.0f, y }, 1.0f, scr::dim); words (g, hz < 1000.0f ? juce::String ((int) hz) : (hz == 2500.0f ? juce::String ("2.5") : juce::String (juce::roundToInt (hz * 0.001f))) + "k", Rect (r.getRight() + 7.0f, y - 6.0f, 36.0f, 12.0f), 10.5f, scr::text, juce::Justification::centredLeft); } line (g, { r.getRight(), r.getY() }, { r.getRight(), r.getBottom() }, 1.6f, scr::text);
    }
};
} // namespace xazaui
