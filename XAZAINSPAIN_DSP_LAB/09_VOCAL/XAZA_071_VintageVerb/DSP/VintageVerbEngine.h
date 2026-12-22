// XAZA VINTAGE VERB - engine (catalogue 071). Early-digital studio reverb character:
//  - programs (Large Hall, Medium Hall, Plate, Room, Chamber) = different ring lengths, diffusion and input taps,
//  - four input diffusers, then a ring of four stages (all-pass + modulated delay + decay filter); the last stage feeds the first,
//  - split decay: Bass and Mid RT60 with an adjustable crossover, plus a Treble cut (low-pass) inside the loop,
//  - converter character: steep band limit (4th-order Butterworth) on the reverb input and output, and optional
//    word-length reduction (16 or 12 bits, plain rounding, no dither) of the reverb output.
// Original design: no code, programs, tunings, coefficients or presets of any product are used.
#pragma once
#include <xazadsp/XazaDSP.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstdint>
#include <vector>

namespace xaza::vdr
{
enum class Program { LargeHall = 0, MediumHall, Plate, Room, Chamber };
enum class Bits { Off = 0, B16, B12 };

struct Settings
{
    Program program = Program::LargeHall;
    float mix = 0.25f;           // 0..1
    float predelayMs = 0.0f;     // 0..300
    float midDecay = 2.0f;       // RT60 above the crossover 0.3..20 s
    float bassDecay = 2.4f;      // RT60 below the crossover 0.3..20 s
    float crossover = 500.0f;    // 100..1500 Hz
    float trebleCut = 7000.0f;   // loop low-pass 1.5k..20k, >= 19.9k = off
    float diffusion = 0.7f;      // 0..1
    float depth = 0.4f;          // 0..1 modulation
    float bandwidth = 12000.0f;  // 6k..20k converter band limit, >= 19.9k = off
    Bits bits = Bits::Off;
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

// per program: all-pass ms, delay ms (4 stages), all-pass gain scale
struct Prog { double ap[4], dl[4]; float apG; };
constexpr double kInMs[4] = { 1.43, 2.17, 3.53, 5.71 };   // input diffusers (scaled by program size)
constexpr Prog kProg[5] = {
    { { 8.9, 11.7, 13.3, 7.1 }, { 71.3, 83.9, 97.1, 61.7 }, 0.62f },   // Large Hall
    { { 6.1, 7.9, 9.3, 5.3 },   { 41.7, 53.3, 47.9, 37.1 }, 0.62f },   // Medium Hall
    { { 3.7, 4.9, 6.1, 4.3 },   { 23.9, 29.3, 31.7, 26.3 }, 0.70f },   // Plate
    { { 2.9, 3.7, 4.7, 3.3 },   { 13.1, 17.9, 15.7, 19.3 }, 0.55f },   // Room
    { { 4.3, 5.7, 7.3, 4.9 },   { 29.9, 23.3, 35.7, 31.1 }, 0.60f },   // Chamber
};
}

class VintageEngine
{
public:
    static constexpr int kStages = 4;

    static double stageLen (const Settings& s, int k, double fs)
    {
        const auto& p = detail::kProg[(int) s.program];
        return std::round (p.ap[k] * 0.001 * fs) + std::round (p.dl[k] * 0.001 * fs);
    }

    static void gains (const Settings& s, double len, double fs, double& gm, double& gb)
    {
        gm = std::pow (10.0, -3.0 * len / (fs * std::clamp ((double) s.midDecay, 0.1, 30.0)));
        gb = std::pow (10.0, -3.0 * len / (fs * std::clamp ((double) s.bassDecay, 0.1, 30.0)));
    }

    /** Predicted RT60 (s): mean over the stages of -3 L / (fs log10 |g(f)|), g including the treble low-pass. */
    static double rt60At (const Settings& s, double hz, double fs)
    {
        const std::complex<double> zi = std::polar (1.0, -dsp::twoPi * hz / fs);
        const double aX = std::exp (-dsp::twoPi * std::clamp ((double) s.crossover, 50.0, 2000.0) / fs);
        const auto lpX = (1.0 - aX) / (1.0 - aX * zi);
        std::complex<double> lpT = 1.0;
        if (s.trebleCut < 19900.0f) { const double aT = std::exp (-dsp::twoPi * std::min ((double) s.trebleCut, 0.45 * fs) / fs); lpT = (1.0 - aT) / (1.0 - aT * zi); }
        double acc = 0;
        for (int k = 0; k < kStages; ++k)
        {
            const double len = stageLen (s, k, fs);
            double gm, gb; gains (s, len, fs, gm, gb);
            const auto g = (gm + (gb - gm) * lpX) * lpT;
            acc += -3.0 * len / (fs * std::log10 (std::max (1e-9, std::abs (g))));
        }
        return acc / kStages;
    }

    /** Magnitude (dB) of one band-limit filter (applied twice: reverb input and output). */
    static double bandLimitDb (const Settings& s, double hz, double fs)
    {
        if (s.bandwidth >= 19900.0f) return 0.0;
        const double fc = std::min ((double) s.bandwidth, 0.45 * fs);
        return dsp::designBiquad (dsp::FilterType::LowPass, fs, fc, 0.5411961).magnitudeDb (hz, fs)
             + dsp::designBiquad (dsp::FilterType::LowPass, fs, fc, 1.3065630).magnitudeDb (hz, fs);
    }

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        for (int k = 0; k < kStages; ++k) { ap[k].prepare ((int) std::ceil (0.014 * fs) + 4); dl[k].prepare ((int) std::ceil (0.1 * fs + 0.002 * fs) + 8); }
        pre.prepare ((int) std::ceil (0.3 * fs) + 8);
        for (auto& d : inD) d.prepare ((int) std::ceil (0.012 * fs) + 4);
        reset();
    }

    void reset()
    {
        for (int k = 0; k < kStages; ++k) { ap[k].clear(); dl[k].clear(); xo[k].z = tr[k].z = 0; apSt[k] = 0; modCur[k] = modStep[k] = 0; }
        pre.clear(); for (auto& b : bl) b.reset(); for (auto& d : inD) d.clear();
        ring = 0; rng = 0x1B873593u; modCount = 0; mixS = -1.0f; lastBw = -1.0f;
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
        const auto& p = detail::kProg[(int) s.program];
        for (int k = 0; k < kStages; ++k)
        {
            apLen[k] = (int) std::round (p.ap[k] * 0.001 * fs);
            dlLen[k] = std::round (p.dl[k] * 0.001 * fs);
            double gm, gb; gains (s, stageLen (s, k, fs), fs, gm, gb);
            gMid[k] = (float) gm; gBass[k] = (float) gb;
            xo[k].set (std::clamp ((double) s.crossover, 50.0, 2000.0), fs);
            trebleOn = s.trebleCut < 19900.0f;
            if (trebleOn) tr[k].set (std::min ((double) s.trebleCut, 0.45 * fs), fs);
            tapA[k] = (int) (dlLen[k] * (0.13 + 0.17 * k)); tapB[k] = (int) (dlLen[k] * (0.83 - 0.11 * k));
            tapC[k] = (int) (dlLen[k] * (0.37 + 0.07 * k)); tapD[k] = (int) (dlLen[k] * (0.61 - 0.13 * k));
        }
        const double scale = p.dl[0] / 71.3 * 0.5 + 0.5;
        for (int k = 0; k < 4; ++k) inLen[k] = std::max (1, (int) std::lround (detail::kInMs[k] * scale * 0.001 * fs));
        inG = 0.7f * std::clamp (s.diffusion, 0.0f, 1.0f);
        apG = p.apG * std::clamp (s.diffusion, 0.0f, 1.0f) / 0.7f;
        apG = std::min (apG, 0.85f);
        preLen = std::max (0, (int) std::lround (std::clamp ((double) s.predelayMs, 0.0, 300.0) * 0.001 * fs));
        modDepth = std::clamp ((double) s.depth, 0.0, 1.0) * 0.0012 * fs;
        width = std::clamp (s.width, 0.0f, 1.5f);
        quant = s.bits == Bits::B16 ? 1.0f / 32768.0f : s.bits == Bits::B12 ? 1.0f / 2048.0f : 0.0f;
        if (s.bandwidth != lastBw)
        {
            lastBw = s.bandwidth;
            const bool on = s.bandwidth < 19900.0f;
            const double fc = std::min ((double) s.bandwidth, 0.45 * fs);
            for (int c = 0; c < 3; ++c)
            {
                bl[2 * c].setCoeffs (on ? dsp::designBiquad (dsp::FilterType::LowPass, fs, fc, 0.5411961) : dsp::BiquadCoeffs {});
                bl[2 * c + 1].setCoeffs (on ? dsp::designBiquad (dsp::FilterType::LowPass, fs, fc, 1.3065630) : dsp::BiquadCoeffs {});
            }
        }
    }

    float rand01() { rng = rng * 1664525u + 1013904223u; return (float) (rng >> 8) * (1.0f / 16777216.0f); }

    float q (float x) const { return quant > 0 ? std::round (x / quant) * quant : x; }

    void tick (float x, float& outL, float& outR)
    {
        // converter: band limit on the reverb input
        float v = (float) bl[1].process (bl[0].process (x));
        pre.push (v);
        v = preLen > 0 ? pre.tap (preLen - 1) : pre.tap (0);
        for (int k = 0; k < 4; ++k)
        {
            const float d = inD[k].tap (inLen[k] - 1), w = v + inG * d;
            inD[k].push (w); v = d - inG * w;
        }
        if (modCount-- <= 0)
        {
            modCount = 1500;
            for (int k = 0; k < kStages; ++k) { const double t = (2.0 * rand01() - 1.0) * modDepth; modStep[k] = (t - modCur[k]) / 1500.0; }
        }
        float u = ring;
        for (int k = 0; k < kStages; ++k)
        {
            if (k == 0) u += v; else if (k == 2) u -= v;
            const float d = ap[k].tap (apLen[k] - 1), w = u + apG * d;
            ap[k].push (w); u = d - apG * w;
            dl[k].push (u);
            modCur[k] += modStep[k];
            float y = dl[k].readAllpass (std::max (1.5, dlLen[k] - 1.0 + modCur[k]), apSt[k]);
            y = gMid[k] * y + (gBass[k] - gMid[k]) * xo[k].lp (y);
            if (trebleOn) y = tr[k].lp (y);
            u = y;
        }
        ring = u;
        float l = dl[0].tap (tapA[0]) - dl[1].tap (tapB[1]) + dl[2].tap (tapA[2]) - dl[3].tap (tapB[3]) + 0.6f * ap[1].tap (apLen[1] / 2)
                + 0.8f * (dl[1].tap (tapC[1]) - dl[3].tap (tapC[3]) + dl[0].tap (tapD[0]) - dl[2].tap (tapD[2]));
        float r = dl[1].tap (tapA[1]) - dl[0].tap (tapB[0]) + dl[3].tap (tapA[3]) - dl[2].tap (tapB[2]) + 0.6f * ap[3].tap (apLen[3] / 2)
                + 0.8f * (dl[0].tap (tapC[0]) - dl[2].tap (tapC[2]) + dl[3].tap (tapD[3]) - dl[1].tap (tapD[1]));
        l = q ((float) bl[3].process (bl[2].process (0.35f * l)));
        r = q ((float) bl[5].process (bl[4].process (0.35f * r)));
        const float mid = 0.5f * (l + r), side = 0.5f * (l - r) * width;
        outL = mid + side; outR = mid - side;
    }

    double fs = 48000.0;
    detail::Line ap[kStages], dl[kStages], pre, inD[4];
    detail::OnePole xo[kStages], tr[kStages];
    dsp::Biquad bl[6];
    float inG = 0.5f, apSt[kStages] {}, gMid[kStages] {}, gBass[kStages] {}, apG = 0.6f, width = 1.0f, mixS = -1.0f, lastBw = -1.0f, quant = 0, ring = 0;
    double dlLen[kStages] {}, modCur[kStages] {}, modStep[kStages] {}, modDepth = 0;
    int apLen[kStages] {}, tapA[kStages] {}, tapB[kStages] {}, tapC[kStages] {}, tapD[kStages] {}, inLen[4] {}, preLen = 0, modCount = 0;
    bool trebleOn = false;
    std::uint32_t rng = 0x1B873593u;
};
}
