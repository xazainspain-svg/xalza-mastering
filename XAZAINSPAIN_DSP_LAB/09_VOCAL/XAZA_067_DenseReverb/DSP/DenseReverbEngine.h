// XAZA DENSE REVERB - engine (catalogue 067). High-density studio reverb:
//  - early reflections from an image-source model of a shoebox room (orders 1 and 2, distance law, wall
//    absorption, air absorption as a per-reflection low-pass, ears 17 cm apart -> stereo),
//  - late field: 6 input all-passes and a 16-line feedback delay network (Householder) with three-band decay
//    (Low / Mid / High RT60 with adjustable crossovers) and smoothed random delay modulation.
// RT60 is set per band: each line's gains are 10^(-3 L / (fs RT60_band)).
// Original design: no code, impulse responses, tunings or presets of any product are used.
#pragma once
#include <xazadsp/XazaDSP.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstdint>
#include <vector>

namespace xaza::drv
{
enum class Space { Studio = 0, Hall, Cathedral, Chamber };

struct Settings
{
    Space space = Space::Hall;
    float mix = 0.25f;           // 0..1
    float predelayMs = 0.0f;     // 0..200 (late field only; early reflections keep their geometric times)
    float decaySec = 2.2f;       // mid RT60 0.2..20
    float size = 1.0f;           // 0.5..2 (room dimensions and line lengths)
    float lowMult = 1.2f;        // 0.25..3
    float lowFreq = 250.0f;      // 60..1000
    float highMult = 0.6f;       // 0.1..1.5
    float highFreq = 4000.0f;    // 1k..16k
    float diffusion = 0.7f;      // 0..1 (input all-pass gain)
    float modulation = 0.3f;     // 0..1
    float earlyLevel = 0.7f;     // 0..1
    float lateLevel = 0.8f;      // 0..1
    float width = 1.0f;          // 0..1.5
};

struct Reflection { double delaySec; float gainL, gainR; };

namespace detail
{
struct Line
{
    std::vector<float> buf; int mask = 0, w = 0;
    void prepare (int maxLen) { int n = 1; while (n < maxLen + 4) n <<= 1; buf.assign ((size_t) n, 0.0f); mask = n - 1; w = 0; }
    void clear() { std::fill (buf.begin(), buf.end(), 0.0f); w = 0; }
    void push (float v) { buf[(size_t) w] = v; w = (w + 1) & mask; }
    float tap (int d) const { return buf[(size_t) ((w - 1 - d) & mask)]; }
    float read (double d) const
    {
        const int i = (int) d; const float f = (float) (d - i);
        const float xm1 = tap (i - 1), x0 = tap (i), x1 = tap (i + 1), x2 = tap (i + 2);
        const float c1 = 0.5f * (x1 - xm1), c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2, c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
        return ((c3 * f + c2) * f + c1) * f + x0;
    }
    /** fractional read with a first-order all-pass (flat magnitude, so modulation adds no high-frequency loss).
        d >= 1.5; ap holds the interpolator's previous output. */
    float readAllpass (double d, float& ap) const
    {
        const int i = (int) std::floor (d - 0.5);   // fraction in [0.5, 1.5)
        const float eta = (float) (d - i), a = (1.0f - eta) / (1.0f + eta);
        const float y = a * tap (i) + tap (i + 1) - a * ap;
        ap = y;
        return y;
    }
};
struct OnePole { float a = 0, z = 0; void set (double fc, double fs) { a = (float) std::exp (-dsp::twoPi * fc / fs); } float lp (float x) { z = x + a * (z - x); return z; } };

// room (m) and line base lengths (ms) per space
constexpr double kRoom[4][3] = { { 7.0, 5.0, 3.0 }, { 32.0, 22.0, 14.0 }, { 55.0, 26.0, 24.0 }, { 14.0, 9.0, 6.0 } };
constexpr double kLineMs[4] = { 9.0, 31.0, 47.0, 17.0 };     // shortest line; others spread up to x2.6
constexpr double kSpread[16] = { 1.000, 1.071, 1.137, 1.213, 1.291, 1.367, 1.453, 1.531, 1.619, 1.709, 1.811, 1.913, 2.027, 2.141, 2.269, 2.399 };
constexpr double kDiffMs[6] = { 1.37, 2.11, 2.93, 3.71, 5.17, 7.03 };
constexpr float kAbsorb[4] = { 0.80f, 0.85f, 0.90f, 0.82f };  // wall reflection factor
} // namespace detail

class ReverbEngine
{
public:
    static constexpr int kN = 16;

    /** Image-source reflections (orders 1-2) for the space and size: delay after the direct sound and L/R gains
        relative to the direct sound (1/r law and wall factor per bounce). Shared by the engine and the display. */
    static std::vector<Reflection> earlyReflections (Space sp, double size)
    {
        const auto& R = detail::kRoom[(int) sp];
        const double Lx = R[0] * size, Ly = R[1] * size, Lz = R[2];
        const double src[3] = { 0.35 * Lx, 0.55 * Ly, 1.6 }, lis[3] = { 0.65 * Lx, 0.45 * Ly, 1.6 };
        const double c = 343.0, ear = 0.085;
        auto dist = [] (const double* a, const double* b) { return std::sqrt ((a[0] - b[0]) * (a[0] - b[0]) + (a[1] - b[1]) * (a[1] - b[1]) + (a[2] - b[2]) * (a[2] - b[2])); };
        const double d0 = dist (src, lis);
        std::vector<Reflection> out;
        const float wall = detail::kAbsorb[(int) sp];
        for (int nx = -2; nx <= 2; ++nx)
            for (int ny = -2; ny <= 2; ++ny)
                for (int nz = -1; nz <= 1; ++nz)
                {
                    const int order = std::abs (nx) + std::abs (ny) + std::abs (nz);
                    if (order == 0 || order > 2) continue;
                    double img[3];
                    const double L3[3] = { Lx, Ly, Lz }; const int n3[3] = { nx, ny, nz };
                    for (int a = 0; a < 3; ++a)
                    {
                        const int n = n3[a];
                        // image along one axis: even n -> n L + s, odd n -> (n + 1) L - s (|n| bounces)
                        img[a] = (n % 2 == 0) ? n * L3[a] + src[a] : (n + 1) * L3[a] - src[a];
                    }
                    const double lL[3] = { lis[0] - ear, lis[1], lis[2] }, lR[3] = { lis[0] + ear, lis[1], lis[2] };
                    const double dl = dist (img, lL), dr = dist (img, lR), dm = 0.5 * (dl + dr);
                    const double g = std::pow ((double) wall, order) * d0 / dm;
                    // simple head shadow: the far ear gets less
                    const double az = (img[0] - lis[0]) / std::max (1e-6, dm);
                    out.push_back ({ (dm - d0) / c, (float) (g * (1.0 - 0.3 * az)), (float) (g * (1.0 + 0.3 * az)) });
                }
        std::sort (out.begin(), out.end(), [] (const Reflection& a, const Reflection& b) { return a.delaySec < b.delaySec; });
        return out;
    }

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        for (auto& l : lines) l.prepare ((int) std::ceil (fs * 0.047 * 2.399 * 2.0) + (int) (fs * 0.004) + 8);
        for (auto& d : diff) d.prepare ((int) std::ceil (fs * 0.00703 * 2.0) + 4);
        pre.prepare ((int) std::ceil (fs * 0.2) + 8);
        er.prepare ((int) std::ceil (fs * 0.6) + 8);
        reset();
    }

    void reset()
    {
        for (auto& l : lines) l.clear();
        for (auto& d : diff) d.clear();
        pre.clear(); er.clear();
        for (auto& f : lowLp) f.z = 0; for (auto& f : highLp) f.z = 0; for (auto& f : erAir) f.z = 0;
        for (int k = 0; k < kN; ++k) { apState[k] = 0; modCur[k] = 0; modTarget[k] = 0; modStep[k] = 0; }
        rng = 0x9E3779B9u; modCount = 0; mixS = -1.0f; lastSpace = -1; lastSize = -1.0f;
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
            const float m = mixS;
            if (numCh > 1) { io[0][i] = inL + m * (wl - inL); io[1][i] = inR + m * (wr - inR); }
            else io[0][i] = inL + m * (0.5f * (wl + wr) - inL);
        }
        mixS = targetMix;
    }

    /** Predicted RT60 (s) at a frequency from the loop gains (mean over the lines). */
    static double rt60At (const Settings& s, double hz, double fs)
    {
        const double w = dsp::twoPi * hz / fs;
        const std::complex<double> zi = std::polar (1.0, -w);
        const double aL = std::exp (-dsp::twoPi * std::clamp ((double) s.lowFreq, 30.0, 2000.0) / fs);
        const double aH = std::exp (-dsp::twoPi * std::clamp ((double) s.highFreq, 500.0, 0.45 * fs) / fs);
        const auto lpL = (1.0 - aL) / (1.0 - aL * zi), lpH = (1.0 - aH) / (1.0 - aH * zi);
        double acc = 0;
        for (int k = 0; k < kN; ++k)
        {
            const double len = lineLen (s, k, fs);
            double gm, gl, gh; gains (s, len, fs, gm, gl, gh);
            const auto g = gm + (gl - gm) * lpL + (gh - gm) * (1.0 - lpH);
            acc += -3.0 * len / (fs * std::log10 (std::max (1e-9, std::abs (g))));
        }
        return acc / kN;
    }

    double sampleRate() const { return fs; }

private:
    static double lineLen (const Settings& s, int k, double fs)
    {
        return detail::kLineMs[(int) s.space] * detail::kSpread[k] * std::clamp ((double) s.size, 0.5, 2.0) * 0.001 * fs;
    }
    static void gains (const Settings& s, double len, double fs, double& gm, double& gl, double& gh)
    {
        const double rt = std::clamp ((double) s.decaySec, 0.1, 30.0);
        gm = std::pow (10.0, -3.0 * len / (fs * rt));
        gl = std::pow (10.0, -3.0 * len / (fs * rt * std::clamp ((double) s.lowMult, 0.1, 4.0)));
        gh = std::pow (10.0, -3.0 * len / (fs * rt * std::clamp ((double) s.highMult, 0.05, 2.0)));
    }

    void configure (const Settings& s)
    {
        for (int k = 0; k < kN; ++k)
        {
            len[k] = std::max (lineLen (s, k, fs), 0.004 * fs + 4.0);
            double gm, gl, gh; gains (s, len[k], fs, gm, gl, gh);
            gMid[k] = (float) gm; gLow[k] = (float) gl; gHigh[k] = (float) gh;
            lowLp[k].set (std::clamp ((double) s.lowFreq, 30.0, 2000.0), fs);
            highLp[k].set (std::clamp ((double) s.highFreq, 500.0, 0.45 * fs), fs);
        }
        const double sz = std::clamp ((double) s.size, 0.5, 2.0);
        for (int k = 0; k < 6; ++k) diffLen[k] = std::max (1, (int) std::lround (detail::kDiffMs[k] * sz * 0.001 * fs));
        diffG = 0.75f * std::clamp (s.diffusion, 0.0f, 1.0f);
        preLen = std::max (0, (int) std::lround (std::clamp ((double) s.predelayMs, 0.0, 200.0) * 0.001 * fs));
        modDepth = std::clamp ((double) s.modulation, 0.0, 1.0) * 0.0015 * fs;
        earlyG = std::clamp (s.earlyLevel, 0.0f, 1.0f); lateG = std::clamp (s.lateLevel, 0.0f, 1.0f);
        width = std::clamp (s.width, 0.0f, 1.5f);
        if ((int) s.space != lastSpace || std::abs (s.size - lastSize) > 1e-6f)
        {
            lastSpace = (int) s.space; lastSize = s.size;
            const auto refl = earlyReflections (s.space, sz);
            nRefl = 0;
            for (const auto& r : refl)
            {
                const int d = (int) std::lround (r.delaySec * fs);
                if (d < 1 || d >= (int) (0.6 * fs) || nRefl >= kMaxRefl) continue;
                reflD[nRefl] = d; reflL[nRefl] = r.gainL; reflR[nRefl] = r.gainR; ++nRefl;
            }
            for (auto& f : erAir) f.set (std::min (0.45 * fs, 9000.0 / sz), fs);   // larger rooms: duller reflections
        }
    }

    float rand01() { rng = rng * 1664525u + 1013904223u; return (float) (rng >> 8) * (1.0f / 16777216.0f); }

    void tick (float x, float& outL, float& outR)
    {
        // early reflections (from the undelayed input)
        er.push (x);
        float eL = 0, eR = 0;
        for (int k = 0; k < nRefl; ++k) { const float v = er.tap (reflD[k] - 1); eL += reflL[k] * v; eR += reflR[k] * v; }
        eL = erAir[0].lp (eL); eR = erAir[1].lp (eR);
        // late: predelay + diffusion
        pre.push (x);
        float v = preLen > 0 ? pre.tap (preLen - 1) : x;
        for (int k = 0; k < 6; ++k)
        {
            const float d = diff[k].tap (diffLen[k] - 1);
            const float w = v + diffG * d;
            diff[k].push (w);
            v = d - diffG * w;
        }
        // smoothed random modulation: new targets every 1024 samples, linear glide
        if (modCount-- <= 0)
        {
            modCount = 1024;
            for (int k = 0; k < kN; ++k) { modTarget[k] = (2.0 * rand01() - 1.0) * modDepth; modStep[k] = (modTarget[k] - modCur[k]) / 1024.0; }
        }
        float o[kN];
        for (int k = 0; k < kN; ++k)
        {
            modCur[k] += modStep[k];
            float y = lines[k].readAllpass (len[k] - 1.0 + modCur[k], apState[k]);
            const float lo = lowLp[k].lp (y), hi = y - highLp[k].lp (y);
            o[k] = gMid[k] * y + (gLow[k] - gMid[k]) * lo + (gHigh[k] - gMid[k]) * hi;
        }
        float sum = 0; for (int k = 0; k < kN; ++k) sum += o[k];
        const float h = 2.0f / kN * sum;
        float lL = 0, lR = 0;
        for (int k = 0; k < kN; ++k)
        {
            lines[k].push (o[k] - h + ((k & 1) ? -v : v) * 0.35f);
            lL += ((k & 2) ? -o[k] : o[k]); lR += ((k & 1) ? -o[k] : o[k]);
        }
        lL *= 0.25f; lR *= 0.25f;
        const float wl = earlyG * eL + lateG * lL, wr = earlyG * eR + lateG * lR;
        const float mid = 0.5f * (wl + wr), side = 0.5f * (wl - wr) * width;
        outL = mid + side; outR = mid - side;
    }

    static constexpr int kMaxRefl = 64;
    double fs = 48000.0;
    std::array<detail::Line, kN> lines;
    std::array<detail::Line, 6> diff;
    detail::Line pre, er;
    std::array<detail::OnePole, kN> lowLp, highLp;
    std::array<detail::OnePole, 2> erAir;
    float apState[kN] {};
    double len[kN] {}, modCur[kN] {}, modTarget[kN] {}, modStep[kN] {}, modDepth = 0;
    float gMid[kN] {}, gLow[kN] {}, gHigh[kN] {}, diffG = 0.5f, earlyG = 0.7f, lateG = 0.8f, width = 1.0f, mixS = -1.0f, lastSize = -1.0f;
    float reflL[kMaxRefl] {}, reflR[kMaxRefl] {};
    int reflD[kMaxRefl] {}, nRefl = 0, diffLen[6] {}, preLen = 0, modCount = 0, lastSpace = -1;
    uint32_t rng = 0x9E3779B9u;
};
} // namespace xaza::drv
