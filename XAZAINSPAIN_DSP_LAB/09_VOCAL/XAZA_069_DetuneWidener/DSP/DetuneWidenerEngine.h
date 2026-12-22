// XAZA DETUNE WIDENER - engine (catalogue 069). Stereo widening by small opposite pitch shifts:
//  - the (focused) mono input feeds pitch shifters built from two crossfaded moving taps (Doppler shift):
//    left voice +Detune cents, right voice -Detune cents, each with its own short delay,
//  - styles: Fixed (one voice per side), Spread (two voices per side: full and half detune, different delays),
//    Drift (detune slowly modulated by a smooth random curve),
//  - Focus: high-pass on the signal that feeds the voices (bass stays centred and mono-safe).
// Equal-power crossfade (sin / cos windows) keeps the voice level constant for wideband material.
// Original design: no code, tunings, curves or presets of any product are used.
#pragma once
#include <xazadsp/XazaDSP.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace xaza::dtw
{
enum class Style { Fixed = 0, Spread, Drift };

struct Settings
{
    Style style = Style::Fixed;
    float detuneCents = 9.0f;   // 0..30
    float delayMs = 8.0f;       // 0..30 extra delay of the voices (on top of the 10 ms window centre)
    float focusHz = 150.0f;     // 20..1000 high-pass on the voice input, <= 20.5 = off
    float width = 1.0f;         // 0..1 (0: both voices in the centre)
    float mix = 0.5f;           // 0..1: out = dry (1 - mix) + voices mix
};

namespace detail
{
constexpr double kWindowSec = 0.020;              // tap sweep length; average voice delay = window / 2
constexpr double kMaxDelaySec = 0.030;
constexpr double kSpreadDelayMs[2] = { 0.0, 7.3 }; // second voice offset in Spread
constexpr double kDriftHz = 0.25;                  // new random detune target rate (Drift)

struct Line
{
    std::vector<float> buf; int mask = 0, w = 0;
    void prepare (int maxLen) { int n = 1; while (n < maxLen + 8) n <<= 1; buf.assign ((size_t) n, 0.0f); mask = n - 1; w = 0; }
    void clear() { std::fill (buf.begin(), buf.end(), 0.0f); w = 0; }
    void push (float v) { buf[(size_t) w] = v; w = (w + 1) & mask; }
    float tap (int d) const { return buf[(size_t) ((w - 1 - d) & mask)]; }
    /** d samples back (d = 0 is the sample pushed last), cubic Hermite */
    float read (double d) const
    {
        const int i = (int) std::floor (d); const float f = (float) (d - i);
        const float xm1 = tap (i - 1), x0 = tap (i), x1 = tap (i + 1), x2 = tap (i + 2);
        const float c1 = 0.5f * (x1 - xm1), c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2, c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
        return ((c3 * f + c2) * f + c1) * f + x0;
    }
};

/** Two-tap Doppler pitch shifter reading a shared line. Phase p in [0,1): tap A delay = base + p W, tap B = base + (p + 0.5 mod 1) W.
    Equal-power windows sin(pi p), cos(pi p) style: wA = sin(pi pA), wB = sin(pi pB) (pB = pA + 0.5 -> wB = |cos(pi pA)|). */
struct Voice
{
    double p = 0.5;   // start with tap A at the window centre (weight 1): at 0 cents the voice is a plain delay of base + W/2
    float process (const Line& line, double base, double W, double ratio)
    {
        // delay change per sample = 1 - ratio (ratio > 1 -> delay shrinks -> pitch up)
        p += (1.0 - ratio) / W;
        p -= std::floor (p);
        double pb = p + 0.5; pb -= std::floor (pb);
        const double wa = std::sin (dsp::twoPi * 0.5 * p), wb = std::sin (dsp::twoPi * 0.5 * pb);
        return (float) (wa * line.read (base + p * W) + wb * line.read (base + pb * W));
    }
};
}

class WidenerEngine
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        line.prepare ((int) std::ceil ((detail::kMaxDelaySec + detail::kWindowSec + 0.010) * fs) + 8);
        driftStep = detail::kDriftHz / fs;
        configured = false;
        reset();
    }

    void reset()
    {
        line.clear(); focus.reset();
        for (auto& v : voices) v.p = 0.5;
        rng = 0x2545F491u; driftPos = 0; driftA = 0.5; driftB = nextRandom();
    }

    void setSettings (const Settings& ns)
    {
        if (! configured || ns.focusHz != s.focusHz)
            focus.setCoeffs (ns.focusHz > 20.5f ? dsp::designBiquad (dsp::FilterType::HighPass, fs, std::min ((double) ns.focusHz, 0.45 * fs)) : dsp::BiquadCoeffs {});
        s = ns; configured = true;
    }

    static double ratioOf (double cents) { return std::pow (2.0, cents / 1200.0); }
    double averageDelayMs() const { return 1000.0 * detail::kWindowSec * 0.5 + s.delayMs; }

    void process (float* L, float* R, int n)
    {
        const double W = detail::kWindowSec * fs;
        const double base = std::clamp ((double) s.delayMs, 0.0, detail::kMaxDelaySec * 1000.0) * 0.001 * fs + 1.0;
        const double c = std::clamp ((double) s.detuneCents, 0.0, 30.0);
        const float mix = std::clamp (s.mix, 0.0f, 1.0f), wid = std::clamp (s.width, 0.0f, 1.0f);
        const double off2 = detail::kSpreadDelayMs[1] * 0.001 * fs;
        for (int i = 0; i < n; ++i)
        {
            const float inL = L[i], inR = R[i];
            line.push ((float) focus.process (0.5 * (inL + inR)));
            double cents = c;
            if (s.style == Style::Drift)
            {
                // smooth random curve in [0.4, 1.6] x detune (raised-cosine interpolation between random targets)
                driftPos += driftStep;
                if (driftPos >= 1.0) { driftPos -= 1.0; driftA = driftB; driftB = nextRandom(); }
                const double t = 0.5 - 0.5 * std::cos (dsp::twoPi * 0.5 * driftPos);
                cents = c * (0.4 + 1.2 * (driftA + (driftB - driftA) * t));
            }
            const double up = ratioOf (cents), dn = ratioOf (-cents);
            float vl = voices[0].process (line, base, W, up);
            float vr = voices[1].process (line, base, W, dn);
            if (s.style == Style::Spread)
            {
                const double uh = ratioOf (0.5 * cents), dh = ratioOf (-0.5 * cents);
                // second pair crossed: half detune down on the left, half up on the right, later in time
                vl = 0.7071f * (vl + voices[2].process (line, base + off2, W, dh));
                vr = 0.7071f * (vr + voices[3].process (line, base + off2, W, uh));
            }
            const float m = 0.5f * (vl + vr), sd = 0.5f * (vl - vr) * wid;
            const float wl = m + sd, wr = m - sd;
            L[i] = inL + mix * (wl - inL);
            R[i] = inR + mix * (wr - inR);
        }
    }

private:
    double nextRandom() { rng = rng * 1664525u + 1013904223u; return (rng >> 8) * (1.0 / 16777216.0); }

    Settings s;
    double fs = 48000.0, driftStep = 0, driftPos = 0, driftA = 0, driftB = 0;
    std::uint32_t rng = 0x2545F491u;
    detail::Line line;
    detail::Voice voices[4];
    dsp::Biquad focus;
    bool configured = false;
};
}
