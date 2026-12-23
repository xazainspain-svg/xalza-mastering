// XAZA skin kit - the controls of the window as solids: the 20 knobs and 6 keys of XazaIdentityTypes.h, modelled with the renderer of Xaza3D.h.
// They stand on the faceplate and are seen from slightly below, with the light from the top left. A picture is rendered once per size,
// position and state, and kept; turning a knob renders one small picture per step.
#pragma once
#include "Xaza3D.h"
#include <map>

namespace xazaui
{
class SolidStore
{
public:
    void knob (Graphics& g, const SolidKnob& k)
    {
        const int step = juce::roundToInt (juce::jlimit (0.0f, 1.0f, k.pos) * 320.0f);
        picture (g, k.full, { juce::roundToInt (k.full.getWidth() * 4.0f), juce::roundToInt (k.full.getHeight() * 4.0f), step, (int) k.on.getARGB(), juce::roundToInt (k.start * 100.0f) }, k.alpha, 1.09f,
                 [&] { shape (k, (float) step / 320.0f); });
    }
    void key (Graphics& g, const SolidKey& k)
    {
        picture (g, k.area, { juce::roundToInt (k.area.getWidth() * 4.0f), juce::roundToInt (k.area.getHeight() * 4.0f), -1 - (k.on ? 1 : 0) - (k.hot ? 2 : 0) - (k.down ? 4 : 0), (int) k.lit.getARGB(), juce::roundToInt (k.radius * 4.0f) }, k.alpha, 1.05f,
                 [&] { cap (k); });
    }

private:
    using Id = std::array<int, 6>;
    template <class Draw> void picture (Graphics& g, Rect area, std::array<int, 5> what, float alpha, float pitch, Draw&& draw)
    {
        const float s = juce::jlimit (1.0f, 3.0f, g.getInternalContext().getPhysicalPixelScaleFactor()); const Id id { what[0], what[1], what[2], what[3], what[4], juce::roundToInt (s * 64.0f) };
        auto it = pictures.find (id);
        if (it == pictures.end())
        {
            if (weight > 6000000) { pictures.clear(); weight = 0; }
            const int pw = juce::jmax (1, (int) std::ceil (area.getWidth() * s)), ph = juce::jmax (1, (int) std::ceil (area.getHeight() * s)); juce::Image img (juce::Image::ARGB, pw, ph, true, juce::SoftwareImageType());
            {
                Graphics ig (img); ig.addTransform (juce::AffineTransform::scale (s)); w.sharpness (s);
                w.begin (area.withZeroOrigin(), rest, { .pitch = pitch, .yaw = 0.0f, .sway = 0.0f, .dist = 9.0f * (what[2] < 0 ? 12.0f : 1.0f) * juce::jmax (1.0f, juce::jmax (area.getWidth(), area.getHeight()) / juce::jmin (area.getWidth(), area.getHeight()) * 0.5f), .lift = 0.16f, .size = 1.0f, .sun = { -0.42f, 0.82f, -0.36f } });
                w.shadowOn (0.0f); draw(); w.end (ig);
            }
            weight += pw * ph; it = pictures.emplace (id, img).first;
        }
        g.setOpacity (alpha); g.drawImageTransformed (it->second, juce::AffineTransform::scale (1.0f / s).translated (area.getX(), area.getY())); g.setOpacity (1.0f);
    }

    // ---------------------------------------------------------------------------------------- parts, in knob radii, on the faceplate (y = 0)
    static V at (float r, float an, float y = 0.0f) { return { r * std::sin (an), y, -r * std::cos (an) }; }
    void lie (float y) { w.move ({ 0, y, 0 }); w.rotX (-halfPi); }
    /** Flat piece cut along a path given as seen on the screen (y down). */
    void cut (Path p, float y, float h) { p.applyTransform (juce::AffineTransform::scale (1.0f, -1.0f)); w.push(); lie (y + h * 0.5f); w.slab (p, h, 0.004f); w.pop(); }
    void ring (float r, float from, float to, float thick, Colour c, float glow = 0.0f, float y = 0.02f)
    {
        if (to - from < 0.01f) return; const int n = juce::jmax (3, (int) ((to - from) * 9.0f)); std::vector<V> q; for (int i = 0; i <= n; ++i) q.push_back (at (r, from + (to - from) * (float) i / (float) n, y)); w.set (c, 0.5f, glow); w.tube (q, thick, 7);
    }
    void ticks (int n, float r0, float r1, float px, Colour c, const SolidKnob& k) { for (int i = 0; i <= n; ++i) { const float an = k.start + (k.end - k.start) * (float) i / (float) n; w.hair (at (r0, an, 0.002f), at (r1, an, 0.002f), px, c); } }
    /** Raised line from r0 to r1 at angle a, on a surface at height y. */
    void line3 (float a, float r0, float r1, float half, float y, Colour c) { w.push(); w.rotY (-a); w.set (c, 0.3f, 0.35f); w.box ({ 0, y, -0.5f * (r0 + r1) }, { half, 0.028f, 0.5f * (r1 - r0) }, 0.012f); w.pop(); }
    void turned (std::initializer_list<Pt> p, Colour c, float shine, int n = 44) { w.set (c, shine); w.lathe ({}, p, n); }
    /** Cushion with round corners: keys, caps and frames. */
    void pad (V c, float hw, float hd, float h, float corner, float bevel, Colour col, float shine, float glow = 0.0f)
    {
        w.set (col.withMultipliedBrightness (0.90f), shine, glow); const float rad = juce::jlimit (0.001f, juce::jmin (hw, hd), corner), in = juce::jmin (hw, hd); const float step[] = { 0.0f, 0.0f, 0.3f * bevel, bevel, bevel * 1.05f, in }, up[] = { 0.0f, h - bevel, h - 0.3f * bevel, h, h, h };
        w.mesh (28, 6, [&] (int i, int j) { const int q = i / 7; const float an = halfPi * ((float) q + (float) (i % 7) / 6.0f), t = juce::jmin (step[j], in), r = juce::jmax (0.0f, rad - t), sx = q == 0 || q == 3 ? 1.0f : -1.0f, sz = q < 2 ? 1.0f : -1.0f, ex = juce::jmax (0.0f, hw - juce::jmax (t, rad)), ez = juce::jmax (0.0f, hd - juce::jmax (t, rad));
                              return c + V { sx * ex + r * std::cos (an), up[j], sz * ez + r * std::sin (an) }; }, nullptr, true, false);
    }

    void cap (const SolidKey& k)
    {
        const float un = 0.5f * juce::jmin (k.area.getWidth(), k.area.getHeight()), hw = w.ax - 1.2f / un, hd = w.ay * 0.92f - 1.6f / un, corner = k.radius / un, bevel = 1.6f / un, px = 1.0f / un; const auto plain = mix (panel, text, k.hot ? 0.24f : 0.14f), rim = mix (panel, text, k.hot ? 0.60f : 0.36f);
        const float high = (k.down ? 1.5f : k.on ? 3.0f : 5.0f) * px; const V c { 0, 0, 0.0f };
        switch (identity.button)
        {
            case Button::Solid: pad (c, hw, hd, high, corner, bevel, k.on ? k.lit : plain, 0.12f, k.on ? 0.35f : 0.0f); break;
            case Button::Push: pad (c, hw, hd, high * 1.35f, corner, bevel * 1.7f, k.on ? k.lit : plain, 0.22f, k.on ? 0.25f : 0.0f); break;
            case Button::Pill: pad (c, hw, hd, high, hd, bevel * 2.6f, k.on ? k.lit : mix (panel, text, k.hot ? 0.16f : 0.07f), 0.18f, k.on ? 0.35f : 0.0f); break;
            case Button::Lamp:
            {
                pad (c, hw, hd, high, corner, bevel, mix (panel, text, k.hot ? 0.18f : 0.10f), 0.12f); const float half = juce::jmin (9.0f / un, hw * 0.5f), z = hd - (un > 11.0f ? 4.5f : 2.0f) * px; w.set (k.on ? k.lit : mix (panel, text, 0.30f), 0.8f, k.on ? 0.95f : 0.0f); w.rod ({ -half, high, z }, { half, high, z }, 1.5f * px);
                if (k.on) for (int i = -2; i <= 2; ++i) w.flare ({ half * 0.45f * (float) i, high + px, z }, 7.0f * px, k.lit.withAlpha (0.30f)); break;
            }
            case Button::Underline: w.set (k.on ? k.lit : rim, 0.6f, k.on ? 0.5f : 0.0f); w.rod ({ -hw, 1.5f * px, hd }, { hw, 1.5f * px, hd }, (k.on ? 1.9f : 1.0f) * px); break;
            case Button::Frame:
            {
                pad (c, hw - 2.0f * px, hd - 2.0f * px, (k.down ? 0.5f : 2.0f) * px, corner, px, k.on ? k.lit : panel, 0.10f, k.on ? 0.35f : 0.0f); const float r = juce::jlimit (px, juce::jmin (hw, hd), corner); std::vector<V> q;
                for (int i = 0; i < 28; ++i) { const int s = i / 7; const float an = halfPi * ((float) s + (float) (i % 7) / 6.0f); q.push_back ({ (s == 0 || s == 3 ? 1.0f : -1.0f) * (hw - r) + r * std::cos (an), 2.0f * px, (s < 2 ? 1.0f : -1.0f) * (hd - r) + r * std::sin (an) }); } w.set (k.on ? mix (k.lit, text, 0.3f) : rim, 0.8f); w.tube (q, 1.0f * px, 7, true); break;
            }
        }
    }

    void shape (const SolidKnob& k, float pos)
    {
        const float un = 0.5f * juce::jmin (k.full.getWidth(), k.full.getHeight()), a = k.start + pos * (k.end - k.start); const auto on = k.on; const Colour body (identity.knobBody), mark (identity.knobMark), rail = mix (panel, text, 0.22f), ink = text;
        if (identity.knob == Knob::Fader || identity.knob == Knob::Wheel || identity.knob == Knob::Tank) { upright (pos, on, body, mark, rail, ink, 1.0f / un); return; }
        const float R = (un - 4.0f) / un; w.scale ({ R, R, R }); const float px = 1.0f / (un * R);
        switch (identity.knob)
        {
            case Knob::Arc:
                ring (0.90f, k.start, k.end, 0.045f, rail); ring (0.90f, k.start, a, 0.062f, on, 0.4f, 0.03f); turned ({ { 0.66f, 0.0f }, { 0.64f, 0.34f }, { 0.60f, 0.42f }, { 0.55f, 0.45f }, { 0.54f, 0.45f }, { 0.0f, 0.45f } }, body, 0.4f); line3 (a, 0.22f, 0.56f, 0.040f, 0.45f, mark); break;
            case Knob::Skirted:
                ticks (10, 0.92f, 1.02f, 1.4f, ink.withMultipliedAlpha (0.8f), k); turned ({ { 0.86f, 0.0f }, { 0.85f, 0.07f }, { 0.80f, 0.11f }, { 0.60f, 0.17f }, { 0.55f, 0.20f } }, body.darker (0.15f), 0.6f); turned ({ { 0.55f, 0.18f }, { 0.51f, 0.58f }, { 0.47f, 0.64f }, { 0.42f, 0.66f }, { 0.0f, 0.66f } }, body, 0.8f);
                line3 (a, 0.05f, 0.44f, 0.036f, 0.66f, mark); line3 (a, 0.58f, 0.80f, 0.036f, 0.15f, mark); break;
            case Knob::Machined:
                ring (0.96f, k.start, k.end, 0.018f, rail); ring (0.96f, k.start, a, 0.036f, on, 0.4f); w.set (body, 0.9f); w.mesh (96, 5, [&] (int i, int j) { const float an = tau * (float) i / 96.0f, r = j == 0 || j == 3 ? 0.80f : j == 4 ? 0.74f : i % 2 ? 0.80f : 0.765f; const float y[] = { 0.0f, 0.05f, 0.40f, 0.44f, 0.50f }; return at (r, an + a, y[j]); }, nullptr, true, false);
                w.set (body, 0.3f); w.mesh (60, 4, [&] (int i, int j) { const float r[] = { 0.74f, 0.52f, 0.50f, 0.0f }; return at (r[j], tau * (float) i / 60.0f, j < 2 ? 0.50f : 0.47f); }, [&] (int i, int j) { return body.brighter ((j == 2 ? 0.0f : 0.30f) + 0.34f * std::cos (2.0f * tau * (float) i / 60.0f + 0.8f)); }, true, false); line3 (a, 0.52f, 0.76f, 0.045f, 0.50f, mark); break;
            case Knob::ChickenHead:
            {
                ticks (10, 0.92f, 1.03f, 1.6f, ink, k); turned ({ { 0.52f, 0.0f }, { 0.52f, 0.08f }, { 0.0f, 0.08f } }, body.darker (0.3f), 0.5f); w.push(); w.rotY (-a); w.set (body, 0.8f);
                w.mesh (48, 5, [&] (int i, int j) { const float t = tau * (float) i / 48.0f, c = std::cos (t), s = std::sin (t), k1[] = { 1.0f, 0.99f, 0.90f, 0.60f, 0.0f }, y[] = { 0.06f, 0.34f, 0.42f, 0.46f, 0.47f }, len = c > 0 ? 0.90f : 0.52f, wide = c > 0 ? 0.40f * std::pow (1.0f - c, 0.62f) + 0.05f : 0.45f; return V { (c > 0 ? (s > 0 ? wide : -wide) * juce::jmin (1.0f, std::abs (s) * 5.0f) : 0.45f * s) * k1[j], y[j] - (c > 0 ? 0.16f * c * (j > 0 ? 1.0f : 0.0f) : 0.0f), -len * c * (j == 4 ? 0.0f : k1[j]) }; }, nullptr, true, false);
                w.set (mark, 0.3f, 0.4f); w.quad ({ -0.045f, 0.475f, -0.20f }, { 0.045f, 0.475f, -0.20f }, { 0.035f, 0.33f, -0.80f }, { -0.035f, 0.33f, -0.80f }); w.pop(); break;
            }
            case Knob::LedRing:
                for (int i = 0; i < 17; ++i) { const float v = (float) i / 16.0f; const V p = at (0.92f, k.start + (k.end - k.start) * v, 0.03f); const bool lit = v <= pos + 0.02f; w.set (lit ? on : rail, 0.9f, lit ? 0.85f : 0.0f); w.ball (p, juce::jmax (0.062f, 1.3f * px)); if (lit) w.flare (p, 0.17f, on.withAlpha (0.45f)); }
                turned ({ { 0.68f, 0.0f }, { 0.67f, 0.26f }, { 0.62f, 0.38f }, { 0.50f, 0.46f }, { 0.30f, 0.50f }, { 0.0f, 0.51f } }, body, 0.9f); w.set (mark, 0.6f, 0.4f); w.ball (at (0.50f, a, 0.45f), 0.075f); break;
            case Knob::Pie:
            {
                turned ({ { 0.96f, 0.0f }, { 0.96f, 0.05f }, { 0.93f, 0.07f }, { 0.0f, 0.07f } }, rail, 0.3f); if (a - k.start > 0.02f) { Path p; p.addPieSegment (disc ({}, 0.90f), k.start, a, 0); w.set (on, 0.5f, 0.25f); cut (p, 0.07f, 0.13f); }
                turned ({ { 0.50f, 0.05f }, { 0.49f, 0.42f }, { 0.44f, 0.48f }, { 0.0f, 0.49f } }, body, 0.6f); w.set (mark, 0.6f, 0.4f); w.ball (at (0.32f, a, 0.49f), 0.085f); break;
            }
            case Knob::Fluted:
                ticks (10, 0.93f, 1.03f, 1.2f, ink.withMultipliedAlpha (0.7f), k); w.set (body, 0.8f); w.mesh (96, 6, [&] (int i, int j) { const float an = tau * (float) i / 96.0f, f = 0.05f * std::cos (12.0f * an); const float r[] = { 0.84f + f, 0.78f + f, 0.74f + f * 0.8f, 0.66f, 0.60f, 0.0f }, y[] = { 0.0f, 0.42f, 0.48f, 0.50f, 0.47f, 0.47f }; return at (r[j], an + a, y[j]); }, nullptr, true, false);
                turned ({ { 0.50f, 0.46f }, { 0.44f, 0.53f }, { 0.25f, 0.57f }, { 0.0f, 0.58f } }, body.brighter (0.15f), 1.0f); line3 (a, 0.52f, 0.80f, 0.045f, 0.50f, mark); break;
            case Knob::Drafted:
            {
                ticks (20, 0.90f, 0.98f, 0.9f, ink.withMultipliedAlpha (0.6f), k); ticks (4, 0.82f, 0.98f, 1.3f, ink, k); const float h = 0.46f; std::vector<V> lo, hi; for (int i = 0; i < 48; ++i) { lo.push_back (at (0.70f, tau * (float) i / 48.0f, 0.005f)); hi.push_back (at (0.62f, tau * (float) i / 48.0f, h)); }
                w.set (body.withAlpha (0.55f), 0.8f); w.lathe ({}, { { 0.70f, 0.0f }, { 0.62f, h }, { 0.0f, h } }, 40); w.wire (lo, 1.2f, ink, true); w.wire (hi, 1.4f, ink, true); for (int i = 0; i < 12; ++i) w.hair (at (0.70f, tau * (float) i / 12.0f, 0.0f), at (0.62f, tau * (float) i / 12.0f, h), 0.8f, ink.withAlpha (0.6f));
                w.set (on, 0.6f, 0.4f); w.rod ({ 0, h + 0.04f, 0 }, at (0.64f, a, h + 0.04f), 0.035f); w.rod (at (0.64f, a, h + 0.04f), at (0.92f, a, 0.04f), 0.035f, 0.02f); w.ball ({ 0, h + 0.04f, 0 }, 0.075f); break;
            }
            case Knob::Capped:
                ring (0.95f, k.start, k.end, juce::jmax (0.012f, 0.6f * px), ink.withMultipliedAlpha (0.99f)); w.set (on, 0.9f, 0.4f); w.ball (at (0.95f, a, 0.04f), 0.085f); turned ({ { 0.80f, 0.0f }, { 0.79f, 0.26f }, { 0.74f, 0.32f }, { 0.68f, 0.34f }, { 0.44f, 0.34f } }, body, 0.6f);
                turned ({ { 0.44f, 0.30f }, { 0.43f, 0.48f }, { 0.36f, 0.57f }, { 0.20f, 0.61f }, { 0.0f, 0.62f } }, Colour (identity.accent), 1.0f); line3 (a, 0.48f, 0.74f, 0.042f, 0.34f, mark); break;
            case Knob::Segments:
            {
                const int n = 15; const float st = (k.end - k.start) / (float) n; for (int i = 0; i < n; ++i) { const bool lit = (float) i + 0.5f <= pos * (float) n; Path p; p.addPieSegment (disc ({}, 0.98f), k.start + st * (float) i + 0.04f, k.start + st * (float) (i + 1) - 0.04f, 0.74f); w.set (lit ? on : rail, 0.6f, lit ? 0.45f : 0.0f); cut (p, 0.0f, lit ? 0.16f : 0.09f); }
                turned ({ { 0.60f, 0.0f }, { 0.58f, 0.40f }, { 0.53f, 0.46f }, { 0.0f, 0.47f } }, body, 0.6f); line3 (a, 0.24f, 0.54f, 0.045f, 0.47f, mark); break;
            }
            case Knob::GlassDome:
            {
                ring (0.94f, k.start, k.end, 0.028f, rail); w.set (mark, 0.9f, 0.4f); w.ball (at (0.94f, a, 0.04f), 0.085f); turned ({ { 0.82f, 0.0f }, { 0.81f, 0.10f }, { 0.76f, 0.14f }, { 0.0f, 0.14f } }, body.darker (0.3f), 0.8f);
                const auto core = mix (body, on, 0.30f + 0.70f * pos); w.set (core, 0.3f, 0.25f + 0.65f * pos); w.blob ({ 0, 0.12f, 0 }, { 0.40f, 0.30f, 0.40f }); w.flare ({ 0, 0.30f, 0 }, 0.30f + 0.55f * pos, on.withAlpha (0.20f + 0.55f * pos)); w.set (mix (body, juce::Colours::white, 0.6f).withAlpha (0.26f), 1.0f); w.lathe ({ 0, 0.12f, 0 }, { { 0.74f, 0.0f }, { 0.70f, 0.22f }, { 0.58f, 0.40f }, { 0.38f, 0.53f }, { 0.18f, 0.58f }, { 0.0f, 0.59f } }, 40); break;
            }
            case Knob::Square:
                ring (0.96f, k.start, k.end, 0.018f, rail); ring (0.96f, k.start, a, 0.036f, on, 0.4f); w.push(); w.rotY (-a); pad ({}, 0.60f, 0.60f, 0.42f, 0.16f, 0.07f, body, 0.6f); w.pop(); line3 (a, 0.10f, 0.52f, 0.045f, 0.42f, mark); break;
            case Knob::HexNut:
            {
                ticks (12, 0.93f, 1.03f, 1.4f, ink.withMultipliedAlpha (0.7f), k); w.push(); w.rotY (-a); Path p, q; p.addPolygon ({}, 6, 0.86f, 0.5236f); q.addPolygon ({}, 6, 0.78f, 0.5236f); w.set (body, 0.7f); cut (p, 0.0f, 0.36f); w.set (body.brighter (0.12f), 0.5f); cut (q, 0.36f, 0.05f); w.pop();
                w.set (body.brighter (0.4f), 1.0f); w.torus ({ 0, 0.42f, 0 }, 0.38f, 0.05f, 36, 8); w.set (body.darker (0.7f), 0.2f); w.plate ({ 0, 0.425f, 0 }, { 0, 1, 0 }, 0.35f); line3 (a, 0.44f, 0.76f, 0.048f, 0.41f, mark); break;
            }
            case Knob::Orbit:
                ring (0.88f, k.start, k.end, 0.026f, rail); ring (0.88f, k.start, a, 0.036f, on, 0.4f); w.set (body, 1.0f); w.ball ({ 0, 0.30f, 0 }, 0.52f); w.set (mark, 0.9f, 0.35f); w.ball (at (0.88f, a, 0.08f), 0.14f); w.flare (at (0.88f, a, 0.10f), 0.30f, on.withAlpha (0.45f)); break;
            case Knob::Reel:
                ring (0.96f, k.start, k.end, 0.018f, rail); ring (0.96f, k.start, a, 0.036f, on, 0.4f); turned ({ { 0.83f, 0.0f }, { 0.83f, 0.20f }, { 0.80f, 0.24f }, { 0.0f, 0.24f } }, body, 0.7f); w.push(); w.rotY (-a); for (int i = 0; i < 3; ++i) { Path p; p.addPieSegment (disc ({}, 0.69f), 0.55f + (float) i * 2.0944f, 1.55f + (float) i * 2.0944f, 0.42f); w.set (panel.darker (0.55f), 0.1f); cut (p, 0.24f, 0.006f); } w.pop();
                turned ({ { 0.18f, 0.24f }, { 0.17f, 0.42f }, { 0.12f, 0.46f }, { 0.0f, 0.46f } }, body.brighter (0.4f), 1.0f); line3 (a, 0.22f, 0.78f, 0.040f, 0.25f, mark); break;
            case Knob::Radar:
            {
                turned ({ { 0.98f, 0.0f }, { 0.98f, 0.14f }, { 0.93f, 0.17f }, { 0.88f, 0.14f }, { 0.60f, 0.08f }, { 0.0f, 0.05f } }, body, 0.5f); for (float q : { 0.32f, 0.60f }) { std::vector<V> c; for (int i = 0; i < 40; ++i) c.push_back (at (q, tau * (float) i / 40.0f, 0.095f)); w.wire (c, 1.0f, mix (body, on, 0.45f), true); }
                for (int i = 0; i < 9; ++i) { const float a0 = a - 0.13f * (float) (i + 1); if (a0 < k.start - 0.2f) break; w.set (on.withAlpha (0.60f * (1.0f - (float) i / 9.0f)), 0.1f, 0.9f); w.tri ({ 0, 0.10f, 0 }, at (0.86f, a0, 0.15f), at (0.86f, a0 + 0.135f, 0.15f)); }
                w.set (mark, 0.6f, 0.5f); w.rod ({ 0, 0.14f, 0 }, at (0.88f, a, 0.19f), 0.035f, 0.024f); w.ball ({ 0, 0.14f, 0 }, 0.10f); w.ball (at (0.88f, a, 0.19f), 0.075f); break;
            }
            case Knob::Drop:
            {
                ring (0.96f, k.start, k.end, 0.018f, rail); w.push(); w.rotY (-a); w.set (on, 0.9f, 0.10f); w.mesh (48, 6, [&] (int i, int j) { const float t = tau * (float) i / 48.0f, c = std::cos (t), s = std::sin (t), k1[] = { 1.0f, 0.98f, 0.90f, 0.72f, 0.45f, 0.0f }, y[] = { 0.0f, 0.12f, 0.22f, 0.31f, 0.36f, 0.38f }, tip = c > 0 ? std::pow (c, 3.0f) : 0.0f; return V { 0.58f * s * (1.0f - 0.62f * tip) * k1[j], y[j], -(0.58f * c + 0.36f * tip) * k1[j] }; }, nullptr, true, false); w.pop();
                w.set (body, 0.9f); w.blob ({ 0, 0.34f, 0 }, { 0.36f, 0.20f, 0.36f }); w.set (mark, 0.4f, 0.4f); w.ball (at (0.72f, a, 0.17f), 0.05f); break;
            }
            case Knob::Fader: case Knob::Wheel: case Knob::Tank: break;
        }
    }

    /** Vertical controls: they use the whole height of the area. One unit is half the short side. */
    void upright (float pos, Colour on, Colour body, Colour mark, Colour rail, Colour ink, float px)
    {
        const float L = w.ay - 9.0f * px, z = L - 2.0f * L * pos, wide = juce::jmin (w.ax * 0.68f, 24.0f * px);
        if (identity.knob == Knob::Fader)
        {
            for (int i = 0; i <= 10; ++i) { const float ty = L - 2.0f * L * (float) i / 10.0f, tl = wide * (i % 5 == 0 ? 1.0f : 0.70f); for (float s : { -1.0f, 1.0f }) w.hair ({ s * wide * 0.34f, 0.0f, ty }, { s * tl, 0.0f, ty }, 1.0f, ink.withAlpha (i % 5 == 0 ? 0.75f : 0.40f)); }
            pad ({}, 4.5f * px, L + 5.0f * px, 1.2f * px, 4.0f * px, px, mix (panel, text, 0.30f), 0.8f); w.set (mix (panel, juce::Colours::black, 0.80f), 0.1f); w.box ({ 0, 1.3f * px, 0 }, { 2.4f * px, 0.15f * px, L + 3.0f * px }); w.set (on, 0.4f, 0.7f); w.box ({ 0, 1.7f * px, 0.5f * (z + L) }, { 1.4f * px, 0.3f * px, juce::jmax (px, 0.5f * (L - z)) });
            const float hw = wide * 0.72f, hd = 8.0f * px, h = 9.0f * px; w.set (body, 0.7f); w.push(); w.move ({ 0, 2.0f * px, z }); w.mesh (2, 9, [&] (int i, int j) { const float e = (float) j / 4.0f - 1.0f, y = h * (1.0f - std::pow (std::abs (e), 5.0f)) - 0.28f * h * (1.0f - e * e); return V { (i ? 1.0f : -1.0f) * hw, y, e * hd }; }, nullptr);
            for (float s : { -1.0f, 1.0f }) w.mesh (9, 2, [&] (int i, int j) { const float e = (float) i / 4.0f - 1.0f, y = h * (1.0f - std::pow (std::abs (e), 5.0f)) - 0.28f * h * (1.0f - e * e); return V { s * hw, j ? y : 0.0f, e * hd }; }, nullptr); w.set (mark, 0.3f, 0.45f); w.box ({ 0, 0.74f * h, 0 }, { hw, 0.4f * px, 1.1f * px }); w.pop();
        }
        else if (identity.knob == Knob::Wheel)
        {
            const float half = juce::jmin (w.ax * 0.40f, 15.0f * px), len = L + 3.0f * px, sink = len * 0.72f, R = std::sqrt (len * len + sink * sink), open = std::asin (len / R); pad ({}, half + 4.0f * px, len + 4.0f * px, 1.5f * px, 5.0f * px, px, mix (panel, juce::Colours::black, 0.55f), 0.5f);
            w.set (body, 0.8f); const int n = 76; w.mesh (n, 4, [&] (int i, int j) { const float e = open * (2.0f * (float) i / (float) (n - 1) - 1.0f), ph = (e / open + 2.0f * pos) * 13.0f, groove = 0.018f * juce::jmax (0.0f, std::cos (ph * tau * 0.5f)) * R; const float x[] = { -half, -half * 0.88f, half * 0.88f, half }, r = R - groove - (j == 0 || j == 3 ? 1.6f * px : 0.0f); return V { x[j], juce::jmax (0.0f, r * std::cos (e) - sink) + 1.5f * px, r * std::sin (e) }; }, nullptr);
            const float e = std::asin (juce::jlimit (-1.0f, 1.0f, 0.90f * z / R)); w.set (mark, 0.4f, 0.5f); w.push(); w.move ({ 0, R * std::cos (e) - sink + 1.6f * px, R * std::sin (e) }); w.rotX (e); w.box ({}, { half * 0.90f, 0.8f * px, 1.3f * px }); w.pop();
            const float x = half + 10.0f * px; w.set (rail, 0.4f); w.rod ({ x, 1.6f * px, -len }, { x, 1.6f * px, len }, 1.6f * px); w.set (on, 0.6f, 0.6f); w.rod ({ x, 1.8f * px, juce::jmin (len - px, z) }, { x, 1.8f * px, len }, 2.3f * px);
        }
        else
        {
            const float r = juce::jmin (w.ax * 0.46f, 16.0f * px), y = r + px, end = juce::jmax (r * 1.1f, L + 3.0f * px - r * 0.4f), in = r * 0.80f, top = end - 2.0f * end * pos; w.set (on, 0.9f, 0.35f); if (pos > 0.004f) { w.rod ({ 0, y, end }, { 0, y, top }, in); w.set (mix (on, juce::Colours::white, 0.35f), 0.6f, 0.4f); w.plate ({ 0, y, top - 0.2f * px }, { 0, 0, -1 }, in * 0.96f); }
            w.set (mix (body, juce::Colours::white, 0.55f).withAlpha (0.24f), 1.0f); w.rod ({ 0, y, -end }, { 0, y, end }, r, r, false); w.set (body, 0.9f); for (float s : { -1.0f, 1.0f }) { w.rod ({ 0, y, s * (end + 3.0f * px) }, { 0, y, s * (end - 1.0f * px) }, r * 1.08f); } w.set (mark, 0.8f, 0.3f); for (float s : { -1.0f, 0.0f, 1.0f }) w.box ({ r * 1.02f, y, s * end * 0.5f }, { 1.6f * px, 1.0f * px, 0.9f * px });
        }
    }

    World w; const Frame rest {}; std::map<Id, juce::Image> pictures; int weight = 0;
};

inline SolidStore& solidStore (std::shared_ptr<void>& s) { if (s == nullptr) s = std::make_shared<SolidStore>(); return *static_cast<SolidStore*> (s.get()); }
inline void drawSolidKnob (Graphics& g, std::shared_ptr<void>& s, const SolidKnob& k) { solidStore (s).knob (g, k); }
inline void drawSolidKey (Graphics& g, std::shared_ptr<void>& s, const SolidKey& k) { solidStore (s).key (g, k); }
inline const bool solidsReady = (solidKnob = &drawSolidKnob, solidKey = &drawSolidKey, true);
} // namespace xazaui
