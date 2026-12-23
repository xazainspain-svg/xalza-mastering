// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// The wing outline is the spectrum of each side, from the bass at the tail to the treble at the tip. The side being heard is solid, the other is glass.
#pragma once
#include "Xaza3D.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 190, "BUTTERFLY: LEFT WING *A*, RIGHT WING *B*; EQUAL MIXES MAKE EQUAL WINGS" };

struct Scene
{
    World w;
    static std::vector<Colour> keys() { return { scr::green, serA }; }
    float wa[48] {}, wb[48] {};
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        const bool ref = p.engine.referencePresent.load(), b = value (p, "listen") > 0.5f; const float diff = ref ? p.engine.readB.shortTerm.load() - p.engine.readA.shortTerm.load() : 0.0f; for (int i = 0; i < 48; ++i) { const auto& own = f.in; wa[i] = ease (wa[i], own[(size_t) i], f.dt, 0.09f); wb[i] = ease (wb[i], ! ref ? 0.08f : b ? f.out[(size_t) i] : unit (own[(size_t) i] + diff / 72.0f), f.dt, 0.09f); } float sa[48], sb[48]; for (int i = 0; i < 48; ++i) { float u = 0.0f, v = 0.0f, n = 0.0f; for (int k = -5; k <= 5; ++k) { const int q = i + k; if (q < 0 || q > 47) continue; const float h = 6.0f - (float) std::abs (k); u += h * wa[q]; v += h * wb[q]; n += h; } sa[i] = u / n; sb[i] = v / n; }
        w.begin (a, f, { .pitch = 0.55f, .yaw = 0.0f, .sway = 0.22f, .lift = 0.05f }); w.base (-0.95f, 0.25f); const float beat = 0.38f + 0.30f * std::sin ((float) f.time * 2.6f); w.move ({ 0, 0.05f + 0.06f * std::sin ((float) f.time * 2.6f + 2.0f), 0 });
        for (int side = 0; side < 2; ++side)
        {
            const float sg = side == 0 ? -1.0f : 1.0f; const auto* wing = side == 0 ? sa : sb; const auto col = side == 0 ? scr::green : serA; const bool heard = (side == 1) == b; const float cf = std::cos (beat), sf = std::sin (beat);
            auto at = [&] (int i, float k) { const float u = (float) i / 47.0f, an = tau * 0.5f * (0.92f - 0.84f * u), lobe = 0.62f + 0.38f * std::abs (std::cos (an + 0.15f)), r = k * (0.16f + 0.84f * wing[i]) * lobe, x = 3.0f * r * std::sin (an), z = -1.75f * r * std::cos (an); return V { sg * (0.06f + x * cf), x * sf * 0.8f + 0.05f * std::sin (5.0f * k), z }; };
            w.set (heard ? col : col.withAlpha (0.38f), 0.7f, heard ? 0.12f : 0.05f); w.mesh (48, 7, [&] (int i, int j) { return at (i, (float) j / 6.0f); }, [&] (int i, int j) { const auto c = j >= 6 ? scr::text : j == 5 ? mix (col, scr::background, 0.45f) : (i / 6 + j) % 3 == 0 ? mix (col, scr::text, 0.45f) : col; return heard ? c : c.withAlpha (0.38f); });
            std::vector<V> rim; for (int i = 0; i < 48; ++i) rim.push_back (at (i, 1.0f)); w.wire (rim, 2.2f, mix (col, scr::text, 0.4f)); for (int i = 3; i < 48; i += 6) { std::vector<V> v; for (int j = 0; j <= 6; ++j) v.push_back (at (i, (float) j / 6.0f) + V { 0, 0.012f, 0 }); w.wire (v, 1.4f, mix (col, scr::background, 0.6f)); }
        }
        w.set (mix (scr::text, scr::background, 0.25f), 0.8f); w.blob ({ 0, 0, 0.28f }, { 0.075f, 0.075f, 0.52f }, 16, 11); w.blob ({ 0, 0.02f, -0.22f }, { 0.11f, 0.11f, 0.22f }, 16, 9); w.ball ({ 0, 0.05f, -0.52f }, 0.105f); for (float s : { -1.0f, 1.0f }) { w.tube ({ { s * 0.03f, 0.10f, -0.58f }, { s * 0.12f, 0.26f, -0.78f }, { s * 0.28f, 0.34f, -0.95f }, { s * 0.42f, 0.32f, -1.05f } }, 0.014f, 6); w.ball ({ s * 0.42f, 0.32f, -1.05f }, 0.035f); }
        w.end (g); words (g, ref ? "B IS " + signedDb (diff) + " AGAINST A" : "NO REFERENCE ON THE SIDECHAIN", Rect (a.getRight() - 260.0f, a.getBottom() - 18.0f, 256.0f, 14.0f), 12.0f, scr::text, juce::Justification::centredRight);
    }
};
} // namespace xazaui
