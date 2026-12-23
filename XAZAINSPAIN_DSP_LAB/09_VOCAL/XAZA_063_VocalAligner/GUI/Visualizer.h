// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Metal teeth of the guide and the dub over two pieces of cloth; each tooth is tilted by the offset found there. Before aligning, the zipper stays open.
#pragma once
#include "Xaza3D.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Left, 220, "ZIP: THE SLIDER CLOSES BOTH TAKES WHERE THE DUB LANDS ON THE GUIDE" };

struct Scene
{
    World w;
    float shut = 0.0f;
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        const auto& r = p.result(); const auto& cap = p.capture(); const bool ok = r.valid(); const int n = 26, first = cap.first.load(), last = cap.last.load(); const bool taken = first >= 0 && last > first; shut = ease (shut, ok ? unit (value (p, "amount") * 0.01f) : 0.0f, f.dt, 0.4f); w.begin (a, f, { .pitch = 0.10f, .yaw = 0.0f, .sway = 0.36f }); w.base (-w.ay * 0.96f, 0.0f); const float top = w.ay * 0.80f, h = w.ay * 1.62f / (float) n, slide = shut * (float) n; auto open = [&] (float k) { return juce::jlimit (0.0f, 1.0f, (k - slide) / 9.0f); }; auto edge = [&] (float k) { const float o = open (k); return 0.075f + 0.40f * o * o; };
        for (int s = 0; s < 2; ++s) { const float sg = s == 0 ? -1.0f : 1.0f; const auto col = s == 0 ? serB : scr::green; w.set (col, 0.15f); w.mesh (40, 9, [&] (int i, int j) { const float k = (float) (n + 1) * (float) i / 39.0f - 0.5f, u = (float) j / 8.0f, e = edge (k); return V { sg * (e + (1.12f - e) * u), top - h * k, 0.05f * std::sin (u * 9.0f + k * 0.25f) * u - 0.02f + 0.22f * open (k) * (1.0f - u) }; }, [&] (int i, int j) { return j == 0 ? mix (col, scr::text, 0.3f) : (i + j) % 2 ? mix (scr::panel, col, 0.42f) : mix (scr::panel, col, 0.34f); }); }
        for (int k = 0; k < n; ++k) for (int s = 0; s < 2; ++s) { const float sg = s == 0 ? -1.0f : 1.0f, kk = (float) k + (s == 0 ? 0.0f : 0.5f), e = edge (kk); float lev = ramp (f.ago ((float) k * 0.12f).out, -48.0f, 0.0f), tilt = 0.0f; if (taken) { const int fr = first + (last - first) * k / n; lev = ramp (cap.level (s == 0 ? cap.guide : cap.dub, fr), -90.0f, -20.0f); if (ok && s == 1 && ! r.offset.empty()) tilt = juce::jlimit (-0.7f, 0.7f, 0.06f * r.offset[(size_t) juce::jlimit (0, (int) r.offset.size() - 1, (int) r.offset.size() * k / n)]) * (1.0f - shut); }
            w.push(); w.move ({ sg * e, top - h * kk, 0.05f + 0.22f * open (kk) }); w.rotZ (tilt - sg * 0.5f * open (kk)); w.set (mix (scr::text, scr::panelEdge, 0.2f), 1.0f); w.box ({ -sg * 0.045f, 0, 0 }, { 0.075f, h * 0.20f, 0.045f }, 0.012f); w.pop(); w.set (s == 0 ? serB : scr::green, 0.4f, 0.2f); const float bw = 0.05f + 0.34f * lev; w.box ({ sg * (e + 0.09f + bw * 0.5f), top - h * kk, 0.08f + 0.18f * open (kk) }, { bw * 0.5f, h * 0.22f, 0.02f + 0.06f * lev }); }
        const float sy = top - h * juce::jmin ((float) n - 1.0f, slide); w.set (mix (scr::text, scr::panelEdge, 0.35f), 1.0f); w.box ({ 0, sy, 0.13f }, { 0.17f, 0.15f, 0.09f }, 0.05f); w.push(); w.move ({ 0, sy - 0.02f, 0.25f }); w.rotX (0.18f + 0.10f * std::sin ((float) f.time * 1.7f)); w.rotX (halfPi); w.scale ({ 0.6f, 1, 1.5f }); w.set (scr::red, 0.9f); w.torus ({ 0, 0, 0.16f }, 0.13f, 0.030f, 30, 8); w.pop(); w.end (g);
        words (g, ok ? juce::String (juce::roundToInt (r.meanAbsMs)) + " ms CLOSED" : taken ? "READY TO ALIGN" : "NO TAKE YET", Rect (a.getWidth(), 15).withCentre ({ a.getCentreX(), a.getBottom() - 6.0f }), 12.0f, scr::text);
    }
};
} // namespace xazaui
