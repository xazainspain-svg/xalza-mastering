// XAZA PLATE REVERB - engine (catalogue 070). Plate-style reverb: no discrete early reflections, very fast
// build-up and a bright, dense tail.
//  - mono input -> predelay -> low cut -> 6 input all-passes (Density),
//  - two-branch figure-of-eight tank (each branch: modulated all-pass, delay, three-band decay filter, all-pass,
//    delay; the end of each branch feeds the other one),
//  - decay set per branch from its length: g = 10^(-3 L / (fs RT60_band)) for Bass / Mid / Damping bands,
//  - stereo from different taps inside both branches.
// The topology is the public figure-of-eight all-pass tank; all lengths, taps and coefficients are this design's own.
#pragma once
#include <xazadsp/XazaDSP.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstdint>
#include <vector>

namespace xaza::plt
{
enum class Plate { Large = 0, Small };

struct Settings
{
    Plate plate = Plate::Large;
    float mix = 0.25f;           // 0..1
    float predelayMs = 0.0f;     // 0..250
    float decaySec = 2.0f;       // mid RT60 0.3..8
    float bassMult = 0.8f;       // RT60 below ~250 Hz relative to Decay, 0.3..1.5
    float damping = 0.5f;        // RT60 above Damp Freq relative to Decay, 0.1..1
    float dampFreq = 4000.0f;    // 1k..12k
    float lowCut = 80.0f;        // input high-pass 20..600 Hz, <= 20.5 = off
    float density = 0.8f;        // 0..1 input diffusion
    float modulation = 0.3f;     // 0..1
    float width = 1.0f;          // 0..1.5
};

namespace detail
{
struct Line
{
    std::vector<float> buf; int mask = 0, w = 0;
    void prepare (int maxLen) { int n = 1; while (n < maxLen + 8) n <<= 1; buf.assign ((size_t) n, 0.0f); mask = n - 1; w = 0; }
    void clear() { std::fill (buf.begin(), buf.end(), 0.0f); w = 0; }
    void push (float v) { buf[(size_t) w] = v; w = (w + 1) & mask; }
    float tap (int d) const { return buf[(size_t) ((w - 1 - d) & mask)]; }
    /** fractional read with a first-order all-pass interpolator (flat magnitude). d >= 1.5 */
    float readAllpass (double d, float& ap) const
    {
        const int i = (int) std::floor (d - 0.5);
        const float eta = (float) (d - i), a = (1.0f - eta) / (1.0f + eta);
        const float y = a * tap (i) + tap (i + 1) - a * ap;
        ap = y;
        return y;
    }
};
struct OnePole { float a = 0, z = 0; void set (double fc, double fs) { a = (float) std::exp (-dsp::twoPi * fc / fs); } float lp (float x) { z = x + a * (z - x); return z; } };

// lengths in ms for the Large plate (Small = x kSmall)
constexpr double kSmall = 0.62;
constexpr double kInMs[6] = { 1.61, 1.19, 4.37, 3.07, 7.93, 11.29 };
constexpr float kInG[6] = { 0.75f, 0.75f, 0.65f, 0.65f, 0.6f, 0.6f };
constexpr double kAp1Ms[2] = { 12.1, 16.7 }, kD1Ms[2] = { 85.2, 72.2 }, kAp2Ms[2] = { 33.5, 42.9 }, kD2Ms[2] = { 68.1, 58.7 };
constexpr float kAp1G = -0.7f, kAp2G = 0.6f;
constexpr double kLowHz = 250.0;
}

class PlateEngine
{
public:
    /** Branch length in samples (sum of its delays and all-pass loops). */
    static double branchLen (const Settings& s, int b, double fs)
    {
        const double k = (s.plate == Plate::Small ? detail::kSmall : 1.0) * 0.001 * fs;
        return std::round (detail::kAp1Ms[b] * k) + std::round (detail::kD1Ms[b] * k) + std::round (detail::kAp2Ms[b] * k) + std::round (detail::kD2Ms[b] * k);
    }

    static void gains (const Settings& s, double len, double fs, double& gm, double& gl, double& gh)
    {
        const double rt = std::clamp ((double) s.decaySec, 0.1, 30.0);
        gm = std::pow (10.0, -3.0 * len / (fs * rt));
        gl = std::pow (10.0, -3.0 * len / (fs * rt * std::clamp ((double) s.bassMult, 0.1, 4.0)));
        gh = std::pow (10.0, -3.0 * len / (fs * rt * std::clamp ((double) s.damping, 0.05, 2.0)));
    }

    /** Predicted RT60 (s) at a frequency: mean over the two branches of -3 L / (fs log10 |g(f)|). */
    static double rt60At (const Settings& s, double hz, double fs)
    {
        const std::complex<double> zi = std::polar (1.0, -dsp::twoPi * hz / fs);
        const double aL = std::exp (-dsp::twoPi * detail::kLowHz / fs);
        const double aH = std::exp (-dsp::twoPi * std::clamp ((double) s.dampFreq, 500.0, 0.45 * fs) / fs);
        const auto lpL = (1.0 - aL) / (1.0 - aL * zi), lpH = (1.0 - aH) / (1.0 - aH * zi);
        double acc = 0;
        for (int b = 0; b < 2; ++b)
        {
            const double len = branchLen (s, b, fs);
            double gm, gl, gh; gains (s, len, fs, gm, gl, gh);
            const auto g = gm + (gl - gm) * lpL + (gh - gm) * (1.0 - lpH);
            acc += -3.0 * len / (fs * std::log10 (std::max (1e-9, std::abs (g))));
        }
        return acc / 2;
    }

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        const double k = 0.001 * fs;
        for (int i = 0; i < 6; ++i) in[i].prepare ((int) std::ceil (detail::kInMs[i] * k) + 4);
        for (int b = 0; b < 2; ++b)
        {
            ap1[b].prepare ((int) std::ceil (detail::kAp1Ms[b] * k + 0.002 * fs) + 8);
            d1[b].prepare ((int) std::ceil (detail::kD1Ms[b] * k) + 4);
            ap2[b].prepare ((int) std::ceil (detail::kAp2Ms[b] * k) + 4);
            d2[b].prepare ((int) std::ceil (detail::kD2Ms[b] * k) + 4);
        }
        pre.prepare ((int) std::ceil (0.25 * fs) + 8);
        reset();
    }

    void reset()
    {
        for (auto& l : in) l.clear();
        for (int b = 0; b < 2; ++b) { ap1[b].clear(); d1[b].clear(); ap2[b].clear(); d2[b].clear(); lowLp[b].z = highLp[b].z = 0; apState[b] = 0; modCur[b] = modStep[b] = 0; }
        pre.clear(); lc.reset(); rng = 0x7F4A7C15u; modCount = 0; mixS = -1.0f; lastCut = -1.0f;
    }

    void process (float* const* io, int numCh, int n, const Settings& s)
    {
        configure (s);
        const float targetMix = std::clamp (s.mix, 0.0f, 1.0f);
        if (mixS < 0) mixS = targetMix;
        const float mixStep = (targetMix - mixS) / (float) std::max (1, n);
        for (int i = 0; i < n; ++i)
        {
            const float inL = io[0][i], inR = numCh > 1 ? io[1][i] : inL;
            float wl, wr;
            tick (0.5f * (inL + inR), wl, wr);
            mixS += mixStep;
            if (numCh > 1) { io[0][i] = inL + mixS * (wl - inL); io[1][i] = inR + mixS * (wr - inR); }
            else io[0][i] = inL + mixS * (0.5f * (wl + wr) - inL);
        }
    }

    double sampleRate() const { return fs; }

private:
    void configure (const Settings& s)
    {
        const double k = (s.plate == Plate::Small ? detail::kSmall : 1.0) * 0.001 * fs;
        for (int i = 0; i < 6; ++i) inLen[i] = std::max (1, (int) std::lround (detail::kInMs[i] * (s.plate == Plate::Small ? detail::kSmall : 1.0) * 0.001 * fs));
        for (int b = 0; b < 2; ++b)
        {
            a1Len[b] = std::round (detail::kAp1Ms[b] * k);
            d1Len[b] = (int) std::round (detail::kD1Ms[b] * k);
            a2Len[b] = (int) std::round (detail::kAp2Ms[b] * k);
            d2Len[b] = (int) std::round (detail::kD2Ms[b] * k);
            double gm, gl, gh; gains (s, branchLen (s, b, fs), fs, gm, gl, gh);
            gMid[b] = (float) gm; gLow[b] = (float) gl; gHigh[b] = (float) gh;
            lowLp[b].set (detail::kLowHz, fs);
            highLp[b].set (std::clamp ((double) s.dampFreq, 500.0, 0.45 * fs), fs);
        }
        inG = std::clamp (s.density, 0.0f, 1.0f);
        preLen = std::max (0, (int) std::lround (std::clamp ((double) s.predelayMs, 0.0, 250.0) * 0.001 * fs));
        modDepth = std::clamp ((double) s.modulation, 0.0, 1.0) * 0.0008 * fs;
        width = std::clamp (s.width, 0.0f, 1.5f);
        if (s.lowCut != lastCut)
        {
            lastCut = s.lowCut;
            lc.setCoeffs (s.lowCut > 20.5f ? dsp::designBiquad (dsp::FilterType::HighPass, fs, std::min ((double) s.lowCut, 0.45 * fs)) : dsp::BiquadCoeffs {});
        }
        // output taps (fractions of each delay), this design's own positions
        for (int b = 0; b < 2; ++b)
        {
            tD1a[b] = (int) (d1Len[b] * (b ? 0.045 : 0.035)); tD1b[b] = (int) (d1Len[b] * (b ? 0.71 : 0.64));
            tA2[b] = (int) (a2Len[b] * (b ? 0.38 : 0.47)); tD2[b] = (int) (d2Len[b] * (b ? 0.52 : 0.41));
        }
    }

    float rand01() { rng = rng * 1664525u + 1013904223u; return (float) (rng >> 8) * (1.0f / 16777216.0f); }

    void tick (float x, float& outL, float& outR)
    {
        pre.push ((float) lc.process (x));
        float v = preLen > 0 ? pre.tap (preLen - 1) : pre.tap (0);
        for (int i = 0; i < 6; ++i)
        {
            const float g = detail::kInG[i] * inG;
            const float d = in[i].tap (inLen[i] - 1), w = v + g * d;
            in[i].push (w);
            v = d - g * w;
        }
        if (modCount-- <= 0)
        {
            modCount = 2048;
            for (int b = 0; b < 2; ++b) { const double t = (2.0 * rand01() - 1.0) * modDepth; modStep[b] = (t - modCur[b]) / 2048.0; }
        }
        const float end[2] = { d2[0].tap (d2Len[0] - 1), d2[1].tap (d2Len[1] - 1) };
        for (int b = 0; b < 2; ++b)
        {
            modCur[b] += modStep[b];
            float u = v + end[1 - b];
            // modulated all-pass
            const float da = ap1[b].readAllpass (a1Len[b] - 1.0 + modCur[b], apState[b]);
            float w = u + detail::kAp1G * da; ap1[b].push (w); u = da - detail::kAp1G * w;
            // delay 1 + three-band decay
            float y = d1[b].tap (d1Len[b] - 1); d1[b].push (u);
            const float lo = lowLp[b].lp (y), hi = y - highLp[b].lp (y);
            y = gMid[b] * y + (gLow[b] - gMid[b]) * lo + (gHigh[b] - gMid[b]) * hi;
            // all-pass 2
            const float db = ap2[b].tap (a2Len[b] - 1);
            w = y + detail::kAp2G * db; ap2[b].push (w); y = db - detail::kAp2G * w;
            d2[b].push (y);
        }
        // stereo: each side sums taps of one branch and subtracts taps of the other
        auto taps = [&] (int b) { return d1[b].tap (tD1a[b]) + d1[b].tap (tD1b[b]) - ap2[b].tap (tA2[b]) + d2[b].tap (tD2[b]); };
        auto extra = [&] (int b) { return d1[b].tap (tD1b[b] / 2) + d2[b].tap (tD2[b] / 3) - d2[b].tap ((d2Len[b] * 7) / 8) + d1[b].tap ((d1Len[b] * 9) / 10) - ap2[b].tap (a2Len[b] / 5); };
        const float l = 0.45f * (taps (1) - 0.7f * extra (0));
        const float r = 0.45f * (taps (0) - 0.7f * extra (1));
        const float mid = 0.5f * (l + r), side = 0.5f * (l - r) * width;
        outL = mid + side; outR = mid - side;
    }

    double fs = 48000.0;
    std::array<detail::Line, 6> in;
    detail::Line ap1[2], d1[2], ap2[2], d2[2], pre;
    detail::OnePole lowLp[2], highLp[2];
    dsp::Biquad lc;
    float apState[2] {}, gMid[2] {}, gLow[2] {}, gHigh[2] {}, inG = 0.8f, width = 1.0f, mixS = -1.0f, lastCut = -1.0f;
    double a1Len[2] {}, modCur[2] {}, modStep[2] {}, modDepth = 0;
    int inLen[6] {}, d1Len[2] {}, a2Len[2] {}, d2Len[2] {}, tD1a[2] {}, tD1b[2] {}, tA2[2] {}, tD2[2] {}, preLen = 0, modCount = 0;
    std::uint32_t rng = 0x7F4A7C15u;
};
}
