// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Beam balance. Weights are the energy below 250 Hz and above 2.5 kHz; the glass beam is the input before correction.
#pragma once
#include "Xaza3D.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Top, 170, "SCALES: LOW END ON THE LEFT PAN, TREBLE ON THE RIGHT; THE POINTER IS THE TILT OF THE OUTPUT" };

struct Scene
{
    World w;
    float t0 = 0.0f, t1 = 0.0f, lo = 0.0f, hi = 0.0f;
    void draw (Graphics& g, Rect a, const Frame& f, auto&)
    {
        const float l = Frame::mean (f.out, 30, 250), h = Frame::mean (f.out, 2500, 16000); t0 = ease (t0, juce::jlimit (-0.16f, 0.16f, (Frame::mean (f.in, 2500, 16000) - Frame::mean (f.in, 30, 250)) * 0.4f), f.dt, 0.35f); t1 = ease (t1, juce::jlimit (-0.16f, 0.16f, (h - l) * 0.4f), f.dt, 0.35f); lo = ease (lo, l, f.dt, 0.1f); hi = ease (hi, h, f.dt, 0.1f);
        w.begin (a, f, { .pitch = 0.26f, .yaw = 0.0f, .sway = 0.14f }); w.base (-1.0f, 0.45f); const float R = 2.75f, y = 0.52f; auto end = [&] (float t, float s) { return V { s * R * std::cos (t), y - s * R * std::sin (t), 0 }; };
        w.set (scr::green, 1.0f); w.lathe ({ 0, -1.0f, 0 }, { { 0.72f, 0.0f }, { 0.72f, 0.07f }, { 0.55f, 0.14f }, { 0.18f, 0.22f }, { 0.09f, 0.40f }, { 0.07f, 1.1f }, { 0.11f, 1.3f }, { 0.06f, 1.42f }, { 0.06f, 1.62f } }); w.rod (end (t1, -1), { 0, y + 0.05f, 0 }, 0.035f, 0.075f); w.rod ({ 0, y + 0.05f, 0 }, end (t1, 1), 0.075f, 0.035f); w.ball ({ 0, y + 0.05f, 0 }, 0.13f); w.set (scr::text.withAlpha (0.28f), 0.8f); w.rod (end (t0, -1), end (t0, 1), 0.03f);
        w.set (scr::red, 0.7f, 0.2f); w.rod ({ 0, y, 0.12f }, { 0.55f * std::sin (t1 * 2.6f), y - 0.62f * std::cos (t1 * 2.6f), 0.12f }, 0.035f, 0.008f); for (int k = -4; k <= 4; ++k) { const float an = 0.13f * (float) k; w.hair ({ 0.70f * std::sin (an), y - 0.70f * std::cos (an), 0.1f }, { (k ? 0.77f : 0.84f) * std::sin (an), y - (k ? 0.77f : 0.84f) * std::cos (an), 0.1f }, 1.6f, scr::text); }
        for (float s : { -1.0f, 1.0f }) { const V e = end (t1, s), pan { e.x, e.y - 0.98f, 0 }; for (int k = 0; k < 3; ++k) { const float an = tau * (float) k / 3.0f + 0.5f; w.hair (e, pan + V { 0.62f * std::sin (an), 0, 0.62f * std::cos (an) }, 1.4f, mix (scr::green, scr::text, 0.4f)); } w.set (scr::green, 1.0f); w.ball (e, 0.06f); w.lathe (pan, { { 0.0f, -0.12f }, { 0.35f, -0.10f }, { 0.58f, -0.04f }, { 0.66f, 0.02f }, { 0.62f, 0.02f }, { 0.35f, -0.05f }, { 0.0f, -0.07f } }, 32);
            const float v = s < 0 ? lo : hi; float b = pan.y - 0.05f; for (int k = 0; k < 5; ++k) { const float q = unit (v * 5.0f - (float) k); if (q <= 0.0f) break; const float r = 0.44f - 0.065f * (float) k; w.set (hue (s < 0 ? 1 : 2), 0.8f); w.rod ({ pan.x, b, 0 }, { pan.x, b + 0.15f * q, 0 }, r); b += 0.16f * q; } }
        w.end (g); for (float s : { -1.0f, 1.0f }) w.label (g, end (t1, s) + V { s * 1.05f, -0.95f, 0 }, s < 0 ? "LOW" : "HIGH", 11.0f, scr::text);
    }
};
} // namespace xazaui
