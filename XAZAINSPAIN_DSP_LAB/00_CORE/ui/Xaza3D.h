// XAZA skin kit - small 3D renderer for the live scenes: perspective, z-buffer, lights, soft shadow, mirror floor and glows, all in software.
// No OpenGL on purpose: a plug-in window must not depend on the graphics driver or share a context with the host. Everything runs on the
// message thread, inside paint(). The user turns the scene with the mouse (Frame::orbitX / orbitY / zoom).
//
//   w.begin (area, frame, { .pitch = 0.3f }); w.set (colour, shine, glow); w.box (...); w.end (g); w.label (g, point, "text", 11.0f, colour);
//
// Units: the short side of the area goes from -1 to 1, the long one from -w.ax to w.ax (or -w.ay to w.ay). x right, y up, z towards the viewer.
#pragma once
#include "XazaVisual.h"
#include <algorithm>
#if JUCE_INTEL
 #include <emmintrin.h>
#elif defined (__ARM_NEON)
 #include <arm_neon.h>
#endif

namespace xazaui
{
struct V
{
    float x = 0.0f, y = 0.0f, z = 0.0f;
    V operator+ (V o) const { return { x + o.x, y + o.y, z + o.z }; }
    V operator- (V o) const { return { x - o.x, y - o.y, z - o.z }; }
    V operator* (float k) const { return { x * k, y * k, z * k }; }
    V operator-() const { return { -x, -y, -z }; }
};
inline float dotOf (V a, V b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline V cross (V a, V b) { return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x }; }
inline float lengthOf (V a) { return std::sqrt (dotOf (a, a)); }
inline V unitOf (V a) { const float l = lengthOf (a); return l > 1.0e-9f ? a * (1.0f / l) : V { 0, 1, 0 }; }
inline V between (V a, V b, float t) { return a + (b - a) * t; }

/** Four colour channels at once, in the order they have in a pixel: blue, green, red, alpha (0..255, premultiplied). */
struct Four
{
   #if JUCE_INTEL
    __m128 v;
    static Four of (float r, float g, float b, float a) { return { _mm_setr_ps (b, g, r, a) }; }
    void add (Four o) { v = _mm_add_ps (v, o.v); }
    juce::uint32 pixel() const { const auto i = _mm_packs_epi32 (_mm_cvttps_epi32 (v), _mm_setzero_si128()); return (juce::uint32) _mm_cvtsi128_si32 (_mm_packus_epi16 (i, i)); }
    juce::uint32 on (juce::uint32 below) const
    {
        const auto o = _mm_setzero_si128(); const auto d = _mm_cvtepi32_ps (_mm_unpacklo_epi16 (_mm_unpacklo_epi8 (_mm_cvtsi32_si128 ((int) below), o), o));
        const auto k = _mm_sub_ps (_mm_set1_ps (1.0f), _mm_mul_ps (_mm_shuffle_ps (v, v, 0xff), _mm_set1_ps (1.0f / 255.0f))); return Four { _mm_add_ps (v, _mm_mul_ps (d, k)) }.pixel();
    }
   #elif defined (__ARM_NEON)
    float32x4_t v;
    static Four of (float r, float g, float b, float a) { const float c[4] { b, g, r, a }; return { vld1q_f32 (c) }; }
    void add (Four o) { v = vaddq_f32 (v, o.v); }
    juce::uint32 pixel() const { const auto i = vqmovun_s32 (vcvtq_s32_f32 (v)); return vget_lane_u32 (vreinterpret_u32_u8 (vqmovn_u16 (vcombine_u16 (i, i))), 0); }
    juce::uint32 on (juce::uint32 below) const
    {
        const auto d = vcvtq_f32_u32 (vmovl_u16 (vget_low_u16 (vmovl_u8 (vreinterpret_u8_u32 (vdup_n_u32 (below)))))); return Four { vaddq_f32 (v, vmulq_n_f32 (d, 1.0f - vgetq_lane_f32 (v, 3) / 255.0f)) }.pixel();
    }
   #else
    float v[4];
    static Four of (float r, float g, float b, float a) { return { { b, g, r, a } }; }
    void add (Four o) { for (int i = 0; i < 4; ++i) v[i] += o.v[i]; }
    juce::uint32 pixel() const { auto k = [] (float x) { return (juce::uint32) juce::jlimit (0, 255, (int) x); }; return k (v[3]) << 24 | k (v[2]) << 16 | k (v[1]) << 8 | k (v[0]); }
    juce::uint32 on (juce::uint32 d) const { const float k = 1.0f - v[3] / 255.0f; return Four { { v[0] + k * (float) (d & 255), v[1] + k * (float) (d >> 8 & 255), v[2] + k * (float) (d >> 16 & 255), v[3] + k * (float) (d >> 24) } }.pixel(); }
   #endif
};

class World
{
public:
    struct View { float pitch = 0.32f, yaw = 0.0f, sway = 0.10f, dist = 0.0f, lift = 0.0f, size = 1.0f; V sun { -0.42f, 0.80f, 0.46f }; };   // radians; lift = height the camera looks at
    float ax = 1.0f, ay = 1.0f, fog = 0.0f;

    void begin (Rect a, const Frame& f, View v)
    {
        area = a; unitPx = juce::jmax (1.0f, juce::jmin (a.getWidth(), a.getHeight()) * 0.5f); ax = a.getWidth() * 0.5f / unitPx; ay = a.getHeight() * 0.5f / unitPx;
        unitPx *= v.size * f.zoom; dist = v.dist > 0.0f ? v.dist : juce::jmax (4.6f, 1.45f * juce::jmax (ax, ay));
        const float yaw = v.yaw + v.sway * std::sin ((float) f.time * 0.45f) + f.orbitX, pitch = juce::jlimit (0.02f, 1.5f, v.pitch + f.orbitY), cy = std::cos (yaw), sy = std::sin (yaw), cp = std::cos (pitch), sp = std::sin (pitch);
        cam.x = { cy, sy * sp, -sy * cp }; cam.y = { 0.0f, cp, sp }; cam.z = { sy, -cy * sp, cy * cp }; cam.t = cam.dir ({ 0.0f, -v.lift, 0.0f });
        key = unitOf (v.sun); keyV = unitOf (cam.dir (key)); model = {}; stack.clear(); soft.clear(); hasGround = false; gloss = 0.0f; fog = 0.0f; ready = false; set (scr::text);
    }

    /** Physical pixels per unit of the picture that is about to be drawn, when it is not the one of the last end(). */
    void sharpness (float s) { lastScale = s; }
    /** Only the shadow: what is under the solids shows through. */
    void shadowOn (float y) { hasGround = true; floorY = y; floorCol = {}; gloss = 0.0f; gridStep = 0.0f; }

    /** Floor under the scene: it takes the shadows, and a mirror image when shiny > 0. Call it before the solids. */
    void ground (float y, Colour c, float shiny = 0.0f, float grid = 0.0f) { hasGround = true; floorY = y; floorCol = c; gloss = shiny; gridStep = grid; }

    void base (float y = -1.0f, float shiny = 0.3f) { ground (y, mix (scr::panel, scr::text, 0.10f), shiny); }

    // -------------------------------------------------------------------------------------------- material and placing
    void set (Colour c, float shiny = 0.35f, float light = 0.0f) { ink4 = inkOf (c); shine = shiny; glowing = light; }
    void push() { stack.push_back (model); }
    void pop() { model = stack.back(); stack.pop_back(); }
    void move (V p) { model.t = model.pos (p); }
    void rotX (float a) { const V y = model.y, z = model.z; const float c = std::cos (a), s = std::sin (a); model.y = y * c + z * s; model.z = z * c - y * s; }
    void rotY (float a) { const V x = model.x, z = model.z; const float c = std::cos (a), s = std::sin (a); model.x = x * c - z * s; model.z = z * c + x * s; }
    void rotZ (float a) { const V x = model.x, y = model.y; const float c = std::cos (a), s = std::sin (a); model.x = x * c + y * s; model.y = y * c - x * s; }
    void scale (V k) { model.x = model.x * k.x; model.y = model.y * k.y; model.z = model.z * k.z; }

    // -------------------------------------------------------------------------------------------- solids
    /** Box with rounded edges when bevel > 0. */
    void box (V c, V h, float bevel = 0.0f)
    {
        const float b = juce::jmin (bevel, h.x, juce::jmin (h.y, h.z)); const V nx { 1, 0, 0 }, ny { 0, 1, 0 }, nz { 0, 0, 1 }; normals();
        auto X = [&] (float sx, float sy, float sz) { return vert (c + V { sx * h.x, sy * (h.y - b), sz * (h.z - b) }, nx * sx); };
        auto Y = [&] (float sx, float sy, float sz) { return vert (c + V { sx * (h.x - b), sy * h.y, sz * (h.z - b) }, ny * sy); };
        auto Z = [&] (float sx, float sy, float sz) { return vert (c + V { sx * (h.x - b), sy * (h.y - b), sz * h.z }, nz * sz); };
        for (float s : { -1.0f, 1.0f })
        {
            four (X (s, -1, -1), X (s, 1, -1), X (s, 1, 1), X (s, -1, 1), true); four (Y (-1, s, -1), Y (1, s, -1), Y (1, s, 1), Y (-1, s, 1), true); four (Z (-1, -1, s), Z (1, -1, s), Z (1, 1, s), Z (-1, 1, s), true);
            if (b > 0.0f) for (float t : { -1.0f, 1.0f })
            {
                four (X (s, t, -1), X (s, t, 1), Y (s, t, 1), Y (s, t, -1), true); four (X (s, -1, t), X (s, 1, t), Z (s, 1, t), Z (s, -1, t), true); four (Y (-1, s, t), Y (1, s, t), Z (1, s, t), Z (-1, s, t), true);
                for (float u : { -1.0f, 1.0f }) face (X (s, t, u), Y (s, t, u), Z (s, t, u), true);
            }
        }
    }
    void ball (V c, float r)
    {
        const V wc = model.pos (c), v = cam.pos (wc); r *= lengthOf (model.x); if (r <= 0.0f || ! std::isfinite (v.x + v.y + v.z)) return; prepare();
        if (ink4.a >= 0.999f) { ballTo (mainT, v, r, 1.0f, 1.0f); if (gloss > 0.0f && wc.y + r > floorY) ballTo (mirrorT, cam.pos ({ wc.x, 2.0f * floorY - wc.y, wc.z }), r, -1.0f, gloss * unit (1.0f - 0.55f * (wc.y - floorY))); }
        else { Soft s; s.kind = 1; s.p[0] = { v.x, v.y, v.z, { ink4.r, ink4.g, ink4.b, ink4.a } }; s.p[1] = { r, shine, glowing, {} }; s.key = invW (v.z); soft.push_back (s); }
        if (hasGround && r * unitPx > 1.2f && ink4.a > 0.3f) { const V u = unitOf (cross (key, { 0, 0, 1 })), q = cross (key, u); V last = wc + u * r; for (int i = 1; i <= 10; ++i) { const float an = tau * (float) i / 10.0f; const V n = wc + (u * std::cos (an) + q * std::sin (an)) * r; shadow (wc, last, n); last = n; } }
    }
    void rod (V a, V b, float ra, float rb, bool caps = true)
    {
        const V d = unitOf (b - a), u = unitOf (cross (d, std::abs (d.y) < 0.9f ? V { 0, 1, 0 } : V { 1, 0, 0 })), q = cross (d, u); const float slope = (ra - rb) / juce::jmax (1.0e-6f, lengthOf (b - a));
        const int n = juce::jlimit (6, 30, 6 + (int) (0.7f * std::sqrt (juce::jmax (ra, rb) * unitPx) * 3.0f)); normals(); Vert a0 {}, b0 {}, ca {}, cb {}, pa {}, pb {};
        if (caps) { ca = vert (a, -d); cb = vert (b, d); }
        for (int i = 0; i <= n; ++i)
        {
            const float an = tau * (float) i / (float) n; const V o = u * std::cos (an) + q * std::sin (an), nn = unitOf (o + d * slope); const auto a1 = vert (a + o * ra, nn), b1 = vert (b + o * rb, nn);
            if (i > 0) { four (a0, a1, b1, b0, ink4.a >= 0.999f && caps); }
            a0 = a1; b0 = b1;
            if (caps) { auto ea = a1, eb = b1; ea.n = ca.n; eb.n = cb.n; if (i > 0) { if (ra > 0.0f) face (ca, pa, ea, true); if (rb > 0.0f) face (cb, pb, eb, true); } pa = ea; pb = eb; }
        }
    }
    void rod (V a, V b, float r) { rod (a, b, r, r); }
    /** Any surface given by a grid of points; colour per point is optional: col (i, j) -> Colour. */
    template <class Pos, class Col> void mesh (int nu, int nv, Pos&& pos, Col&& col, bool loopU = false, bool loopV = false)
    {
        if (nu < 2 || nv < 2) return;
        pts.resize ((size_t) (nu * nv)); vts.resize ((size_t) (nu * nv)); const int cu = loopU ? nu : nu - 1, cv = loopV ? nv : nv - 1;
        for (int j = 0; j < nv; ++j) for (int i = 0; i < nu; ++i) pts[(size_t) (j * nu + i)] = model.pos (pos (i, j));
        auto pt = [&] (int i, int j) { i = loopU ? (i + nu) % nu : juce::jlimit (0, nu - 1, i); j = loopV ? (j + nv) % nv : juce::jlimit (0, nv - 1, j); return pts[(size_t) (j * nu + i)]; };
        for (int j = 0; j < nv; ++j) for (int i = 0; i < nu; ++i)
        {
            auto& v = vts[(size_t) (j * nu + i)]; v.have = 0; V du = pt (i + 1, j) - pt (i - 1, j), dv = pt (i, j + 1) - pt (i, j - 1);
            if (dotOf (du, du) < 1.0e-10f) { const int jj = j == 0 ? 1 : j - 1; du = pt (i + 1, jj) - pt (i - 1, jj); }   // poles
            v.w = pt (i, j); v.v = cam.pos (v.w); v.n = cam.dir (unitOf (cross (du, dv)));
            if constexpr (std::is_same_v<std::decay_t<Col>, std::nullptr_t>) v.c = ink4; else v.c = inkOf (col (i, j));
        }
        for (int j = 0; j < cv; ++j) for (int i = 0; i < cu; ++i) { const int i1 = (i + 1) % nu, j1 = (j + 1) % nv; four (vts[(size_t) (j * nu + i)], vts[(size_t) (j * nu + i1)], vts[(size_t) (j1 * nu + i1)], vts[(size_t) (j1 * nu + i)], false); }
    }
    template <class Pos> void mesh (int nu, int nv, Pos&& pos) { mesh (nu, nv, std::forward<Pos> (pos), nullptr); }
    void torus (V c, float R, float r, int nu = 40, int nv = 12) { mesh (nu, nv, [&] (int i, int j) { const float a = tau * (float) i / (float) nu, b = tau * (float) j / (float) nv, k = R + r * std::cos (b); return c + V { k * std::sin (a), r * std::sin (b), k * std::cos (a) }; }, nullptr, true, true); }   // axis y
    void blob (V c, V h, int nu = 22, int nv = 13) { mesh (nu, nv, [&] (int i, int j) { const float a = tau * (float) i / (float) nu, b = 3.14159f * (float) j / (float) (nv - 1); return c + V { h.x * std::sin (b) * std::sin (a), h.y * std::cos (b), h.z * std::sin (b) * std::cos (a) }; }, nullptr, true, false); }
    /** Profile (radius, height) turned around the y axis. */
    void lathe (V c, const std::vector<Pt>& prof, int n = 28) { mesh (n, (int) prof.size(), [&] (int i, int j) { const float a = tau * (float) i / (float) n; const auto q = prof[(size_t) j]; return c + V { q.x * std::sin (a), q.y, q.x * std::cos (a) }; }, nullptr, true, false); }
    /** Round tube along points; r (i) and col (i) per point. */
    template <class R, class Col> void tube (const std::vector<V>& p, R&& r, Col&& col, int n = 8, bool loop = false)
    {
        const int m = (int) p.size(); if (m < 2) return;
        frames.resize ((size_t) m); V u {};
        for (int i = 0; i < m; ++i) { const V d = unitOf (p[(size_t) (loop ? (i + 1) % m : juce::jmin (m - 1, i + 1))] - p[(size_t) (loop ? (i + m - 1) % m : juce::jmax (0, i - 1))]); if (i == 0) u = unitOf (cross (d, std::abs (d.y) < 0.9f ? V { 0, 1, 0 } : V { 1, 0, 0 })); u = unitOf (u - d * dotOf (u, d)); frames[(size_t) i] = { u, cross (d, u) }; }
        auto pos = [&] (int i, int j) { const float a = tau * (float) i / (float) n; const auto& q = frames[(size_t) j]; return p[(size_t) j] + (q.first * std::cos (a) + q.second * std::sin (a)) * r (j); };
        if constexpr (std::is_same_v<std::decay_t<Col>, std::nullptr_t>) mesh (n, m, pos, nullptr, true, loop); else mesh (n, m, pos, [&] (int, int j) { return col (j); }, true, loop);
    }
    void tube (const std::vector<V>& p, float r, int n = 8, bool loop = false) { tube (p, [r] (int) { return r; }, nullptr, n, loop); }
    /** Path (x right, y UP) given a thickness: front at z = +depth / 2. */
    void slab (const Path& path, float depth, float tolerance = 0.01f)
    {
        std::vector<std::pair<Pt, Pt>> edges; std::vector<float> ys;
        for (juce::PathFlatteningIterator it (path, {}, tolerance); it.next();) { edges.push_back ({ { it.x1, it.y1 }, { it.x2, it.y2 } }); ys.push_back (it.y1); ys.push_back (it.y2); }
        std::sort (ys.begin(), ys.end()); ys.erase (std::unique (ys.begin(), ys.end(), [] (float a, float b) { return b - a < 1.0e-5f; }), ys.end()); normals(); const float z = depth * 0.5f;
        struct Cut { float x0, x1, mid; int dir; }; std::vector<Cut> cuts;
        for (size_t k = 0; k + 1 < ys.size(); ++k)
        {
            const float y0 = ys[k], y1 = ys[k + 1], ym = 0.5f * (y0 + y1); cuts.clear();
            for (const auto& e : edges) if ((e.first.y < ym) != (e.second.y < ym)) { const Pt a = e.first, b = e.second; auto x = [a, b] (float y) { return a.x + (b.x - a.x) * (y - a.y) / (b.y - a.y); }; cuts.push_back ({ x (y0), x (y1), x (ym), b.y > a.y ? 1 : -1 }); }
            std::sort (cuts.begin(), cuts.end(), [] (const Cut& a, const Cut& b) { return a.mid < b.mid; }); int wind = 0;
            for (size_t i = 0; i + 1 < cuts.size(); ++i) { wind += path.isUsingNonZeroWinding() ? cuts[i].dir : 1; if (path.isUsingNonZeroWinding() ? wind == 0 : (wind & 1) == 0) continue; const auto &l = cuts[i], &r = cuts[i + 1]; for (float s : { 1.0f, -1.0f }) four (vert ({ l.x0, y0, s * z }, { 0, 0, s }), vert ({ r.x0, y0, s * z }, { 0, 0, s }), vert ({ r.x1, y1, s * z }, { 0, 0, s }), vert ({ l.x1, y1, s * z }, { 0, 0, s }), true); }
        }
        if (depth > 0.0f) for (const auto& [a, b] : edges) { const V n = unitOf ({ b.y - a.y, a.x - b.x, 0.0f }); four (vert ({ a.x, a.y, z }, n), vert ({ b.x, b.y, z }, n), vert ({ b.x, b.y, -z }, n), vert ({ a.x, a.y, -z }, n), false); }
    }
    /** Solid letters, centred at the origin of the current placing. */
    void letters (const juce::String& s, float height, float depth)
    {
        juce::GlyphArrangement ga; ga.addLineOfText (titleFont (100.0f), s, 0.0f, 0.0f); Path p; ga.createPath (p); const auto b = p.getBounds(); if (b.isEmpty()) return;
        const float k = height / 100.0f; p.applyTransform (juce::AffineTransform::translation (-b.getCentreX(), -b.getCentreY()).scaled (k, -k)); slab (p, depth, 0.01f * juce::jmax (0.2f, height));
    }
    void quad (V a, V b, V c, V d) { normals(); const V n = cross (b - a, d - a); four (vert (a, n), vert (b, n), vert (c, n), vert (d, n), false); }
    void tri (V a, V b, V c) { normals(); const V n = cross (b - a, c - a); face (vert (a, n), vert (b, n), vert (c, n), false); }
    void plate (V c, V n, float r, int k = 28) { normals(); const V d = unitOf (n), u = unitOf (cross (d, std::abs (d.y) < 0.9f ? V { 0, 1, 0 } : V { 1, 0, 0 })), q = cross (d, u); const auto m = vert (c, d); Vert last {}; for (int i = 0; i <= k; ++i) { const float a = tau * (float) i / (float) k; const auto e = vert (c + (u * std::cos (a) + q * std::sin (a)) * r, d); if (i > 0) face (m, last, e, false); last = e; } }

    // -------------------------------------------------------------------------------------------- light and lines (not lit)
    void hair (V a, V b, float px, Colour c)
    {
        P p = toP (cam.pos (model.pos (a)), c), q = toP (cam.pos (model.pos (b)), c); if (p.z <= 0.0f || q.z <= 0.0f) return; prepare();
        const float dx = q.x - p.x, dy = q.y - p.y, l = std::sqrt (dx * dx + dy * dy); if (l < 0.01f) return; const float w = px * 0.5f * pxScale, nx = -dy / l * w, ny = dx / l * w;
        P a0 = p, a1 = p, b0 = q, b1 = q; a0.x += nx; a0.y += ny; a1.x -= nx; a1.y -= ny; b0.x += nx; b0.y += ny; b1.x -= nx; b1.y -= ny; solid (a0, b0, b1, c.isOpaque()); solid (a0, b1, a1, c.isOpaque());
    }
    void wire (const std::vector<V>& p, float px, Colour c, bool loop = false) { for (size_t i = 0; i + 1 < p.size(); ++i) hair (p[i], p[i + 1], px, c); if (loop && p.size() > 2) hair (p.back(), p.front(), px, c); }
    /** Soft halo. */
    void flare (V c, float r, Colour col) { const V v = cam.pos (model.pos (c)); if (r <= 0.0f || col.getAlpha() == 0 || invW (v.z) <= 0.0f || ! std::isfinite (r + v.x + v.y)) return; const auto k = inkOf (col); Soft s; s.kind = 2; s.p[0] = { v.x, v.y, v.z, { k.r, k.g, k.b, k.a } }; s.p[1] = { r, 0, 0, {} }; s.key = invW (v.z); soft.push_back (s); }

    // -------------------------------------------------------------------------------------------- picture
    Pt at (V p) const { const V v = cam.pos (model.pos (p)); const float k = unitPx * juce::jmax (0.05f, invW (v.z)); return { area.getCentreX() + v.x * k, area.getCentreY() - v.y * k }; }
    void label (Graphics& g, V p, const juce::String& s, float h, Colour c, float dx = 0.0f, float dy = 0.0f) const { words (g, s, Rect (180.0f, h + 5.0f).withCentre (at (p).translated (dx, dy)), h, c); }
    void end (Graphics& g)
    {
        prepare();
        if (hasGround && ! floorCol.isTransparent()) floorTo (g);
        std::stable_sort (soft.begin(), soft.end(), [] (const Soft& a, const Soft& b) { return a.key < b.key; });
        for (const auto& s : soft)
        {
            if (s.kind == 0) raster<Blend> (mainT, s.p[0], s.p[1], s.p[2]);
            else if (s.kind == 1) { const auto keep = ink4; const float k1 = shine, k2 = glowing; ink4 = { s.p[0].c[0], s.p[0].c[1], s.p[0].c[2], s.p[0].c[3] }; shine = s.p[1].y; glowing = s.p[1].z; ballTo (mainT, { s.p[0].x, s.p[0].y, s.p[0].z }, s.p[1].x, 1.0f, 1.0f); ink4 = keep; shine = k1; glowing = k2; }
            else flareTo (mainT, s);
        }
        if (hasGround) shadowTo (g);
        if (gloss > 0.0f) show (g, mirrorT, mirrorImg, 1);
        show (g, mainT, mainImg, over); lastScale = g.getInternalContext().getPhysicalPixelScaleFactor(); ready = false;
    }

private:
    struct M { V x { 1, 0, 0 }, y { 0, 1, 0 }, z { 0, 0, 1 }, t {}; V dir (V p) const { return x * p.x + y * p.y + z * p.z; } V pos (V p) const { return dir (p) + t; } };
    struct Ink { float r, g, b, a; };                       // 0..255, alpha 0..1
    struct P { float x, y, z; float c[4]; };                // pixels, 1 / w, premultiplied colour 0..255
    struct Vert { V w, v, n; Ink c; mutable P lit[2], dark, deep; mutable int have = 0; };   // world, camera, normal in camera space; then what its faces share: seen from the front and from behind, shadow, reflection
    struct Soft { int kind = 0; P p[3]; float key = 0; };
    struct Target { int w = 0, h = 0, y0 = 0, y1 = 0; float s = 1.0f; std::vector<juce::uint32> pix; std::vector<float> z; };
    enum Mode { Solid, Blend, Most };

    static Ink inkOf (Colour c) { return { (float) c.getRed(), (float) c.getGreen(), (float) c.getBlue(), c.getFloatAlpha() }; }
    float invW (float z) const { const float w = 1.0f - z / dist; return w > 0.12f ? 1.0f / w : 0.0f; }
    P toP (V v, Colour c) const { const auto k = inkOf (c); const float iz = invW (v.z), a = k.a; return { sx (v.x * iz), sy (v.y * iz), iz, { k.r * a, k.g * a, k.b * a, 255.0f * a } }; }
    float sx (float x) const { return (area.getWidth() * 0.5f + x * unitPx) * pxScale; }
    float sy (float y) const { return (area.getHeight() * 0.5f - y * unitPx) * pxScale; }
    void normals() { nX = cam.dir (cross (model.y, model.z)); nY = cam.dir (cross (model.z, model.x)); nZ = cam.dir (cross (model.x, model.y)); }
    Vert vert (V p, V n) const { Vert v; v.w = model.pos (p); v.v = cam.pos (v.w); v.n = unitOf (nX * n.x + nY * n.y + nZ * n.z); v.c = ink4; return v; }

    /** Key light, sky and floor bounce, highlight and rim. */
    void light (V n, V v, const Ink& c, float (&out)[4]) const
    {
        const V e = unitOf ({ -v.x, -v.y, dist - v.z }), h = unitOf (keyV + e); const float ne = dotOf (n, e), nk = dotOf (n, keyV);
        const float d = 0.34f + 0.10f * n.y + 0.72f * juce::jmax (0.0f, nk) + 0.12f * juce::jmax (0.0f, ne); float s = juce::jmax (0.0f, dotOf (n, h)); s *= s; s *= s; s *= s; s = s * s * (0.35f + 0.65f * s * s) * shine;
        const float back = 1.0f - juce::jmax (0.0f, ne), rim = 0.30f * back * back * back * shine, lit = d + rim + (1.08f - d) * glowing, white = 255.0f * (s * (1.0f - 0.6f * glowing) + 0.4f * rim), f = fog > 0.0f ? unit (-v.z * fog) : 0.0f;
        const float fr = (float) scr::panel.getRed(), fg = (float) scr::panel.getGreen(), fb = (float) scr::panel.getBlue(); auto one = [&] (float k, float q) { return juce::jlimit (0.0f, 255.0f, (k * lit + white) * (1.0f - f) + q * f) * c.a; };
        out[0] = one (c.r, fr); out[1] = one (c.g, fg); out[2] = one (c.b, fb); out[3] = 255.0f * juce::jmin (1.0f, c.a + (c.a < 1.0f ? s : 0.0f));
    }
    void four (const Vert& a, const Vert& b, const Vert& c, const Vert& d, bool closed) { face (a, b, c, closed); face (a, c, d, closed); }
    void face (const Vert& a, const Vert& b, const Vert& c, bool closed)
    {
        const V mid = (a.v + b.v + c.v) * (1.0f / 3.0f), n = a.n + b.n + c.n; const bool front = dotOf (n, V { 0, 0, dist } - mid) >= 0.0f, opaque = a.c.a >= 0.999f && b.c.a >= 0.999f && c.c.a >= 0.999f; const Vert* q[] = { &a, &b, &c }; prepare();
        if (hasGround && a.c.a > 0.3f && (front || ! closed)) { bool ok = true; for (const auto* v : q) { if ((v->have & 4) == 0) { v->dark = shade (v->w); v->have |= 4; } ok = ok && v->dark.z > 0.0f; } if (ok) raster<Most> (shadowT, a.dark, b.dark, c.dark); }
        if (closed && opaque && ! front && gloss <= 0.0f) return;
        const int side = front ? 0 : 1;
        for (const auto* v : q) if ((v->have & 1 << side) == 0)
        {
            auto& p = v->lit[side]; const float iz = invW (v->v.z); p.z = std::isfinite (v->v.x + v->v.y) ? iz : 0.0f; v->have |= 1 << side; if (p.z <= 0.0f) continue;
            p.x = sx (v->v.x * iz); p.y = sy (v->v.y * iz); light (front ? v->n : -v->n, v->v, v->c, p.c);
        }
        for (const auto* v : q) if (v->lit[side].z <= 0.0f) return;
        if (! (closed && opaque && ! front)) solid (a.lit[side], b.lit[side], c.lit[side], opaque);
        if (gloss > 0.0f && opaque)
        {
            for (const auto* v : q) if ((v->have & 8) == 0)
            {
                const float r = mirrorT.s / pxScale; const V m = cam.pos ({ v->w.x, 2.0f * floorY - v->w.y, v->w.z }); const float iz = invW (m.z); v->deep.x = sx (m.x * iz) * r; v->deep.y = sy (m.y * iz) * r; v->deep.z = iz; v->have |= 8;
            }
            P p[3]; for (int i = 0; i < 3; ++i) { p[i] = q[i]->deep; if (p[i].z <= 0.0f) return; const float k = gloss * unit (1.0f - 0.55f * juce::jmax (0.0f, q[i]->w.y - floorY)); for (int j = 0; j < 4; ++j) p[i].c[j] = q[i]->lit[side].c[j] * k; }
            raster<Solid> (mirrorT, p[0], p[1], p[2]);
        }
    }
    void solid (const P& a, const P& b, const P& c, bool opaque) { if (opaque) raster<Solid> (mainT, a, b, c); else { Soft s; s.p[0] = a; s.p[1] = b; s.p[2] = c; s.key = (a.z + b.z + c.z) / 3.0f; soft.push_back (s); } }
    /** Where the light throws a point on the floor; z = 0 when it does not. */
    P shade (V q) const
    {
        const float up = q.y - floorY; if (! (up >= -0.02f)) return {}; const V v = cam.pos (q - key * (up / key.y)); const float iz = invW (v.z), k = shadowT.s / pxScale; return { sx (v.x * iz) * k, sy (v.y * iz) * k, iz, { 0, 0, 0, 200.0f * juce::jmax (0.25f, 1.0f - 0.35f * up) } };
    }
    void shadow (V a, V b, V c) { const P p = shade (a), q = shade (b), r = shade (c); if (p.z > 0.0f && q.z > 0.0f && r.z > 0.0f) raster<Most> (shadowT, p, q, r); }

    static juce::uint32 pack (const float* c) { return Four::of (c[0], c[1], c[2], c[3]).pixel(); }
    static void over1 (juce::uint32& d, float r, float g, float b, float a) { d = Four::of (r, g, b, a).on (d); }
    template <Mode mode> static void raster (Target& t, const P& a, const P& b, const P& c)
    {
        const float top = juce::jmin (a.y, b.y, c.y), bottom = juce::jmax (a.y, b.y, c.y); const int y0 = juce::jmax (0, (int) std::ceil (juce::jmax (-1.0f, top - 0.51f))), y1 = juce::jmin (t.h - 1, (int) std::floor (juce::jmin ((float) t.h, bottom - 0.49f)));
        if (y0 > y1 || juce::jmax (a.x, b.x, c.x) < 0.0f || juce::jmin (a.x, b.x, c.x) > (float) t.w) return;
        const float x1 = b.x - a.x, v1 = b.y - a.y, x2 = c.x - a.x, v2 = c.y - a.y, area2 = x1 * v2 - x2 * v1; if (std::abs (area2) < 1.0e-3f) return;
        const float inv = 1.0f / area2; float dx[5], dy[5], o[5]; const float va[5] { a.c[0], a.c[1], a.c[2], a.c[3], a.z }, vb[5] { b.c[0], b.c[1], b.c[2], b.c[3], b.z }, vc[5] { c.c[0], c.c[1], c.c[2], c.c[3], c.z };
        for (int i = 0; i < 5; ++i) { const float p = vb[i] - va[i], q = vc[i] - va[i]; dx[i] = (p * v2 - q * v1) * inv; dy[i] = (q * x1 - p * x2) * inv; o[i] = va[i] + dx[i] * (0.5f - a.x) + dy[i] * (0.5f - a.y); }
        t.y0 = juce::jmin (t.y0, y0); t.y1 = juce::jmax (t.y1, y1); const P* q[] = { &a, &b, &c, &a }; const auto step = Four::of (dx[0], dx[1], dx[2], dx[3]);
        for (int y = y0; y <= y1; ++y)
        {
            const float yc = (float) y + 0.5f; float l = 1.0e9f, r = -1.0e9f;
            for (int i = 0; i < 3; ++i) { const P &u = *q[i], &v = *q[i + 1]; if (u.y == v.y || yc < juce::jmin (u.y, v.y) - 0.01f || yc > juce::jmax (u.y, v.y) + 0.01f) continue; const float x = u.x + (v.x - u.x) * juce::jlimit (0.0f, 1.0f, (yc - u.y) / (v.y - u.y)); l = juce::jmin (l, x); r = juce::jmax (r, x); }
            if (r < l) continue; const int i0 = juce::jmax (0, (int) std::ceil (juce::jmax (-1.0f, l - 0.505f))), i1 = juce::jmin (t.w - 1, (int) std::floor (juce::jmin ((float) t.w, r - 0.495f)));
            const float fy = (float) y, fx = (float) i0; auto at = [&] (int i) { return o[i] + dy[i] * fy + dx[i] * fx; }; float depth = at (4), cover = at (3); auto v = Four::of (at (0), at (1), at (2), cover); auto* px = t.pix.data() + (size_t) y * (size_t) t.w; auto* pz = mode == Most ? nullptr : t.z.data() + (size_t) y * (size_t) t.w;
            if constexpr (mode == Solid) { for (int x = i0; x <= i1; ++x) { if (depth > pz[x]) { pz[x] = depth; px[x] = v.pixel(); } depth += dx[4]; v.add (step); } }
            else if constexpr (mode == Blend) { for (int x = i0; x <= i1; ++x) { if (depth >= pz[x]) px[x] = v.on (px[x]); depth += dx[4]; v.add (step); } }
            else { for (int x = i0; x <= i1; ++x) { px[x] = juce::jmax (px[x], (juce::uint32) juce::jlimit (0, 255, (int) cover)); cover += dx[3]; } }
        }
    }
    void ballTo (Target& t, V c, float r, float flip, float strength)
    {
        const float iz = invW (c.z), k = t.s / pxScale; if (iz <= 0.0f) return; const float cx = sx (c.x * iz) * k, cy = sy (c.y * iz) * k, R = juce::jmax (0.6f, r * iz * unitPx * t.s), dz = (invW (juce::jmin (c.z + r, dist * 0.85f)) - iz), i1 = 1.0f / R;
        const int y0 = juce::jmax (0, (int) std::floor (cy - R)), y1 = juce::jmin (t.h - 1, (int) std::ceil (cy + R)), x0 = juce::jmax (0, (int) std::floor (cx - R)), x1 = juce::jmin (t.w - 1, (int) std::ceil (cx + R)); if (y0 > y1 || x0 > x1) return;
        t.y0 = juce::jmin (t.y0, y0); t.y1 = juce::jmax (t.y1, y1); const bool opaque = ink4.a >= 0.999f;
        for (int y = y0; y <= y1; ++y)
        {
            const float v = (cy - (float) y - 0.5f) * i1; auto* px = t.pix.data() + (size_t) y * (size_t) t.w; auto* pz = t.z.data() + (size_t) y * (size_t) t.w;
            for (int x = x0; x <= x1; ++x)
            {
                const float u = ((float) x + 0.5f - cx) * i1, d = u * u + v * v; if (d > 1.0f) continue; const float n = std::sqrt (1.0f - d), z = iz + dz * n; if (z <= pz[x]) continue;
                float q[4]; Ink ink = ink4; if (! opaque) ink.a = juce::jmin (1.0f, ink.a * (0.55f + 1.3f * (1.0f - n) * (1.0f - n))); light ({ u, v * flip, n }, { c.x + u * r, c.y + v * r, c.z + n * r }, ink, q);
                if (opaque) { pz[x] = z; if (strength < 1.0f) for (float& e : q) e *= strength; px[x] = pack (q); } else over1 (px[x], q[0], q[1], q[2], q[3]);
            }
        }
    }
    void flareTo (Target& t, const Soft& s) const
    {
        const float iz = s.key, cx = sx (s.p[0].x * iz), cy = sy (s.p[0].y * iz), R = s.p[1].x * iz * unitPx * pxScale, i2 = 1.0f / (R * R); if (R < 0.5f) return; const auto* c = s.p[0].c; const float front = invW (juce::jmin (s.p[0].z + 0.5f * s.p[1].x, dist * 0.85f));
        const int y0 = juce::jmax (0, (int) std::floor (cy - R)), y1 = juce::jmin (t.h - 1, (int) std::ceil (cy + R)), x0 = juce::jmax (0, (int) std::floor (cx - R)), x1 = juce::jmin (t.w - 1, (int) std::ceil (cx + R)); if (y0 > y1 || x0 > x1) return; t.y0 = juce::jmin (t.y0, y0); t.y1 = juce::jmax (t.y1, y1);
        for (int y = y0; y <= y1; ++y) { const float v = (float) y + 0.5f - cy; auto* px = t.pix.data() + (size_t) y * (size_t) t.w; const auto* pz = t.z.data() + (size_t) y * (size_t) t.w; for (int x = x0; x <= x1; ++x) { const float u = (float) x + 0.5f - cx, d = 1.0f - (u * u + v * v) * i2; if (d <= 0.0f || pz[x] > front) continue; const float a = d * d * c[3]; if (a > 0.004f) over1 (px[x], c[0] * a, c[1] * a, c[2] * a, 255.0f * a); } }
    }

    // -------------------------------------------------------------------------------------------- buffers
    void prepare()
    {
        if (ready) return;
        ready = true; const float shown = juce::jlimit (1.0f, 3.0f, lastScale), px = area.getWidth() * area.getHeight() * shown * shown; over = px * 4.0f < 2.8e6f ? 2 : 1; const float s = px > 2.8e6f ? shown * std::sqrt (2.8e6f / px) : shown;
        size (mainT, s * (float) over, over, true); if (gloss > 0.0f) size (mirrorT, juce::jmin (1.0f, s), 1, true); if (hasGround) size (shadowT, juce::jlimit (0.25f, 1.0f, 50.0f / juce::jmin (area.getWidth(), area.getHeight())), 1, false); pxScale = mainT.s;
    }
    void size (Target& t, float s, int multiple, bool depth) const
    {
        const int w = juce::jmax (1, (int) std::ceil (area.getWidth() * s / (float) multiple)) * multiple, h = juce::jmax (1, (int) std::ceil (area.getHeight() * s / (float) multiple)) * multiple; const auto n = (size_t) w * (size_t) h; t.s = s;
        if (w != t.w || h != t.h) { t.w = w; t.h = h; t.pix.assign (n, 0); if (depth) t.z.assign (n, 0.0f); }
        else if (t.y1 >= t.y0) { const auto a = (std::ptrdiff_t) t.y0 * w, b = ((std::ptrdiff_t) t.y1 + 1) * w; std::fill (t.pix.begin() + a, t.pix.begin() + b, 0u); if (depth) std::fill (t.z.begin() + a, t.z.begin() + b, 0.0f); }
        t.y0 = h; t.y1 = -1;
    }
    void show (Graphics& g, const Target& t, juce::Image& img, int by) const
    {
        const int w = t.w / by, h = t.h / by; if (t.y1 < t.y0) return;
        if (img.getWidth() != w || img.getHeight() != h) img = juce::Image (juce::Image::ARGB, w, h, true, juce::SoftwareImageType());
        {
            juce::Image::BitmapData d (img, juce::Image::BitmapData::writeOnly);
            for (int y = 0; y < h; ++y)
            {
                auto* o = reinterpret_cast<juce::PixelARGB*> (d.getLinePointer (y)); if (y * by + by - 1 < t.y0 || y * by > t.y1) { std::fill (o, o + w, juce::PixelARGB (0, 0, 0, 0)); continue; }
                const auto* p = t.pix.data() + (size_t) (y * by) * (size_t) t.w; if (by == 1) { for (int x = 0; x < w; ++x) o[x].setARGB ((juce::uint8) (p[x] >> 24), (juce::uint8) (p[x] >> 16), (juce::uint8) (p[x] >> 8), (juce::uint8) p[x]); continue; }
                const auto* q = p + t.w; for (int x = 0; x < w; ++x) { juce::uint32 lo = 0, hi = 0; for (auto e : { p[2 * x], p[2 * x + 1], q[2 * x], q[2 * x + 1] }) { lo += e & 0xff00ffu; hi += e >> 8 & 0xff00ffu; } o[x].setARGB ((juce::uint8) (hi >> 18), (juce::uint8) (lo >> 18), (juce::uint8) (hi >> 2), (juce::uint8) (lo >> 2)); }
            }
        }
        const float s = (float) by / t.s; g.setOpacity (1.0f); g.drawImageTransformed (img, juce::AffineTransform::scale (s).translated (area.getX(), area.getY()));
    }
    void floorTo (Graphics& g)
    {
        const float wide = 3.0f * juce::jmax (ax, ay), deep = juce::jmax (2.6f, 0.35f * dist); auto spot = [&] (float x, float z) { V v = cam.pos ({ x, floorY, z }); const float k = unitPx * juce::jlimit (0.05f, 8.0f, 1.0f / juce::jmax (0.125f, 1.0f - v.z / dist)); return Pt (area.getCentreX() + v.x * k, area.getCentreY() - v.y * k); };
        const Pt a = spot (-wide, -deep), b = spot (wide, -deep), c = spot (wide, deep), d = spot (-wide, deep); Path p; p.startNewSubPath (a); p.lineTo (b); p.lineTo (c); p.lineTo (d); p.closeSubPath(); const float back = juce::jmax (a.y, b.y), front = juce::jmax (back + 20.0f, juce::jmin (area.getBottom() + 20.0f, juce::jmax (c.y, d.y)));
        g.setGradientFill (juce::ColourGradient (floorCol.withAlpha (0.0f), 0.0f, back, floorCol, 0.0f, front, false)); g.fillPath (p);
        if (gridStep > 0.0f)   // behind the solids, straight into the picture: long lines are slow to draw as paths
        {
            const auto ink = inkOf (scr::text); auto rule = [&] (Pt u, Pt v)
            {
                auto& t = mainT; Pt p = (u - area.getPosition()) * pxScale, q = (v - area.getPosition()) * pxScale; const bool flat = std::abs (q.x - p.x) >= std::abs (q.y - p.y); if (! flat) { std::swap (p.x, p.y); std::swap (q.x, q.y); } if (p.x > q.x) std::swap (p, q);
                const int len = flat ? t.w : t.h, side = flat ? t.h : t.w, i0 = juce::jmax (0, (int) p.x), i1 = juce::jmin (len - 1, (int) q.x); const float slope = (q.y - p.y) / juce::jmax (1.0e-3f, q.x - p.x), y0 = (back - area.getY()) * pxScale, fall = 1.0f / ((front - back) * pxScale);
                for (int i = i0; i <= i1; ++i)
                {
                    const float m = p.y + ((float) i + 0.5f - p.x) * slope - 0.5f * (float) over; if (m < 0.0f || m > (float) (side - over)) continue; const int c = (int) m;
                    for (int k = 0; k < over; ++k) { const int x = flat ? i : c + k, y = flat ? c + k : i; auto& d = t.pix[(size_t) y * (size_t) t.w + (size_t) x]; const float al = 0.13f * unit (((float) y - y0) * fall); if (d == 0u) d = Four::of (ink.r * al, ink.g * al, ink.b * al, 255.0f * al).pixel(); }
                }
                t.y0 = 0; t.y1 = t.h - 1;
            };
            for (float x = -std::floor (wide / gridStep) * gridStep; x <= wide; x += gridStep) rule (spot (x, -deep), spot (x, deep));
            for (float z = -deep; z <= deep; z += gridStep) rule (spot (-wide, z), spot (wide, z));
        }
    }
    void shadowTo (Graphics& g)
    {
        auto& t = shadowT; if (t.y1 < t.y0) return; const int w = t.w; soften.resize (t.pix.size()); t.y0 = juce::jmax (0, t.y0 - 2); t.y1 = juce::jmin (t.h - 1, t.y1 + 2);
        for (int pass = 0; pass < 2; ++pass)
        {
            for (int y = t.y0; y <= t.y1; ++y) { const auto* p = t.pix.data() + (size_t) y * (size_t) w; auto* o = soften.data() + (size_t) y * (size_t) w; for (int x = 1; x < w - 1; ++x) o[x] = p[x - 1] + p[x] + p[x + 1]; o[0] = 2 * p[0] + p[juce::jmin (1, w - 1)]; o[w - 1] = 2 * p[w - 1] + p[juce::jmax (0, w - 2)]; }
            for (int y = t.y0; y <= t.y1; ++y) { const auto *m = soften.data() + (size_t) y * (size_t) w, *u = y > t.y0 ? m - w : m, *d = y < t.y1 ? m + w : m; auto* o = t.pix.data() + (size_t) y * (size_t) w; for (int x = 0; x < w; ++x) o[x] = (u[x] + m[x] + d[x]) / 9; }
        }
        for (auto p = t.pix.begin() + (std::ptrdiff_t) t.y0 * w, e = t.pix.begin() + ((std::ptrdiff_t) t.y1 + 1) * w; p != e; ++p) *p = (*p * 7 / 10) << 24;
        g.setImageResamplingQuality (Graphics::mediumResamplingQuality); show (g, t, shadowImg, 1);
    }

    Rect area; float unitPx = 1.0f, dist = 5.0f, pxScale = 1.0f, lastScale = 1.0f, floorY = -1.0f, gloss = 0.0f, gridStep = 0.0f, shine = 0.35f, glowing = 0.0f; int over = 2; bool hasGround = false, ready = false;
    M cam, model; V key, keyV, nX, nY, nZ; Ink ink4 { 255, 255, 255, 1 }; Colour floorCol; std::vector<M> stack; std::vector<Soft> soft; std::vector<V> pts; std::vector<Vert> vts; std::vector<std::pair<V, V>> frames;
    Target mainT, mirrorT, shadowT; std::vector<juce::uint32> soften; juce::Image mainImg, mirrorImg, shadowImg;
};
} // namespace xazaui

#include "XazaSolid.h"
