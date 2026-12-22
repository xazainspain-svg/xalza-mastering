// XAZA CLASSIC REVERB - engine (catalogue 066). Algorithmic reverb: predelay -> early reflections + input diffusion
// (4 all-passes) -> 8-line feedback delay network (Householder matrix) with per-line modulated delays and two-band
// decay (low band x Bass Mult), loop high cut, colour bandwidth, decorrelated stereo outputs, width and mix.
// Decay is set as RT60: each line's gain is 10^(-3 L / (fs RT60)), so the measured RT60 follows the control.
// Original design: no code, tunings or presets of any product are used.
#pragma once
#include <xazadsp/XazaDSP.h>
#include <algorithm>
#include <array>
#include <complex>
#include <cmath>
#include <vector>

namespace xaza::crv
{
enum class Mode { Room = 0, Chamber, Hall, Plate, Ambience };
enum class Colour { Clean = 0, Warm, Dark };

struct Settings
{
    Mode mode = Mode::Hall;
    Colour colour = Colour::Clean;
    float mix = 0.3f;              // 0..1
    float predelayMs = 10.0f;      // 0..250
    float decaySec = 2.5f;         // RT60 0.2..20
    float size = 1.0f;             // 0.5..1.5 (scales delay lengths)
    float bassMult = 1.0f;         // 0.5..2 (RT60 multiplier at low frequencies; first-order shelf at 500 Hz)
    float highCutHz = 8000.0f;     // in-loop damping 1k..20k (20k = off)
    float lowCutHz = 20.0f;        // wet high-pass 20..500
    float modRate = 0.8f;          // Hz 0.1..5
    float modDepth = 0.3f;         // 0..1
    float early = 0.5f;            // early/late balance 0..1 (0 = late only, 1 = early only)
    float width = 1.0f;            // 0..1.5
};

namespace detail
{
struct Line
{
    std::vector<float> buf; int mask = 0, w = 0;
    void prepare (int maxLen) { int n = 1; while (n < maxLen + 4) n <<= 1; buf.assign ((size_t) n, 0.0f); mask = n - 1; w = 0; }
    void clear() { std::fill (buf.begin(), buf.end(), 0.0f); w = 0; }
    void push (float v) { buf[(size_t) w] = v; w = (w + 1) & mask; }
    float tap (int d) const { return buf[(size_t) ((w - 1 - d) & mask)]; }
    /** fractional read (Hermite), d >= 1 */
    float read (double d) const
    {
        const int i = (int) d; const float f = (float) (d - i);
        const float xm1 = tap (i - 1), x0 = tap (i), x1 = tap (i + 1), x2 = tap (i + 2);
        const float c1 = 0.5f * (x1 - xm1), c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2, c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
        return ((c3 * f + c2) * f + c1) * f + x0;
    }
};
struct OnePole { float a = 0, z = 0; void set (double fc, double fs) { a = (float) std::exp (-dsp::twoPi * fc / fs); } float lp (float x) { z = x + a * (z - x); return z; } };

// base delay lengths (ms) for the 8 FDN lines, mutually prime-ish ratios
constexpr double kLines[5][8] = {
    { 11.3, 13.7, 15.1, 17.9, 19.3, 21.1, 23.9, 26.3 },   // Room
    { 23.1, 27.7, 31.3, 34.1, 37.9, 41.3, 45.7, 49.9 },   // Chamber
    { 37.3, 43.1, 49.7, 55.3, 61.1, 67.9, 73.3, 81.7 },   // Hall
    { 17.1, 21.7, 25.3, 29.9, 33.1, 37.3, 41.9, 46.1 },   // Plate
    { 5.3, 6.7, 7.9, 9.1, 10.3, 11.9, 13.1, 14.3 },        // Ambience
};
constexpr double kDiff[4] = { 4.71, 3.59, 12.73, 9.31 };   // input all-pass lengths (ms)
constexpr double kDiffScale[5] = { 0.7, 1.0, 1.2, 1.0, 0.5 };
constexpr float kDiffCoef[5] = { 0.62f, 0.68f, 0.70f, 0.78f, 0.6f };
// early reflections: (ms, gain) per side; Plate has none
constexpr double kErL[5][6][2] = {
    { { 4.1, 0.8 }, { 7.7, 0.6 }, { 11.3, 0.5 }, { 14.9, 0.4 }, { 19.7, 0.3 }, { 24.1, 0.2 } },
    { { 7.3, 0.7 }, { 13.1, 0.55 }, { 19.9, 0.45 }, { 27.1, 0.35 }, { 33.7, 0.25 }, { 41.3, 0.18 } },
    { { 12.1, 0.6 }, { 21.7, 0.45 }, { 33.1, 0.35 }, { 45.7, 0.28 }, { 59.3, 0.2 }, { 73.9, 0.14 } },
    { { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 } },
    { { 2.3, 0.9 }, { 4.7, 0.7 }, { 6.9, 0.55 }, { 9.7, 0.4 }, { 12.1, 0.3 }, { 15.3, 0.2 } },
};
constexpr double kErRShift[6] = { 1.37, 0.83, 1.21, 0.91, 1.11, 0.87 };
// output sign patterns (rows of an 8x8 Hadamard matrix) -> two decorrelated outputs
constexpr float kOutL[8] = { 1, 1, 1, 1, 1, 1, 1, 1 };
constexpr float kOutR[8] = { 1, -1, 1, -1, 1, -1, 1, -1 };
} // namespace detail

class ReverbEngine
{
public:
    static constexpr int kN = 8;

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        const double maxScale = 1.5 * 1.25;
        for (auto& l : lines) l.prepare ((int) std::ceil (fs * 0.0817 * maxScale) + (int) (fs * 0.004) + 8);
        for (auto& d : diff) d.prepare ((int) std::ceil (fs * 0.0127 * 1.2 * 1.5) + 4);
        pre.prepare ((int) std::ceil (fs * 0.25) + 8);
        er.prepare ((int) std::ceil (fs * 0.0739 * 1.5 * 1.4) + 8);
        reset();
    }

    void reset()
    {
        for (auto& l : lines) l.clear();
        for (auto& d : diff) d.clear();
        pre.clear(); er.clear();
        for (auto& f : lowSplit) f.z = 0; for (auto& f : lowSplit2) f.z = 0; for (auto& f : loopLp) f.z = 0;
        for (auto& f : bw) f.z = 0; for (auto& f : bw2) f.z = 0; for (auto& f : hp) f.z = 0;
        phase = 0.0; mixS = -1.0f;
    }

    /** stereo in/out (in place). numCh 1 or 2. */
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

    double sampleRate() const { return fs; }

    /** Predicted RT60 (s) at a frequency, from the loop gains and filters (mean over the 8 lines), for the display. */
    static double rt60At (const Settings& s, double hz, double fs)
    {
        const int m = (int) s.mode;
        const double rt = std::clamp ((double) s.decaySec, 0.1, 30.0), rtLow = rt * std::clamp ((double) s.bassMult, 0.25, 4.0);
        const double w = dsp::twoPi * hz / fs;
        const std::complex<double> zi = std::polar (1.0, -w);
        const double aS = std::exp (-dsp::twoPi * 500.0 / fs);
        const double aL = std::exp (-dsp::twoPi * std::clamp ((double) s.highCutHz, 500.0, 0.45 * fs) / fs);
        const bool damp = s.highCutHz < 19900.0f;
        double acc = 0;
        for (int k = 0; k < kN; ++k)
        {
            const double len = detail::kLines[m][k] * 0.001 * fs * std::clamp ((double) s.size, 0.5, 1.5);
            const double gHi = std::pow (10.0, -3.0 * len / (fs * rt)), gLo = std::pow (10.0, -3.0 * len / (fs * rtLow));
            const auto lp = (1.0 - aS) / (1.0 - aS * zi);
            auto g = gHi + (gLo - gHi) * lp;
            if (damp) g *= (1.0 - aL) / (1.0 - aL * zi);
            acc += -3.0 * len / (fs * std::log10 (std::max (1e-9, std::abs (g))));
        }
        return acc / kN;
    }

    /** Early reflection taps (ms after the predelay, gain) for the display; mode-dependent, scaled by size. */
    static std::vector<std::pair<double, double>> earlyTaps (const Settings& s)
    {
        std::vector<std::pair<double, double>> v;
        const int m = (int) s.mode;
        for (int k = 0; k < 6; ++k)
            if (detail::kErL[m][k][1] > 0)
            {
                v.push_back ({ detail::kErL[m][k][0] * s.size, detail::kErL[m][k][1] });
                v.push_back ({ detail::kErL[m][k][0] * detail::kErRShift[k] * s.size, -detail::kErL[m][k][1] });
            }
        return v;
    }

private:
    void configure (const Settings& s)
    {
        const int m = (int) s.mode;
        const double size = std::clamp ((double) s.size, 0.5, 1.5);
        const double rt = std::clamp ((double) s.decaySec, 0.1, 30.0), rtLow = rt * std::clamp ((double) s.bassMult, 0.25, 4.0);
        for (int k = 0; k < kN; ++k)
        {
            const double len = std::max (detail::kLines[m][k] * 0.001 * fs * size, modDepthMax() + 4.0);
            baseLen[k] = len;
            gHi[k] = (float) std::pow (10.0, -3.0 * len / (fs * rt));
            gLo[k] = (float) std::pow (10.0, -3.0 * len / (fs * rtLow));
            lowSplit[k].set (500.0, fs);
            loopLp[k].set (std::clamp ((double) s.highCutHz, 500.0, 0.45 * fs), fs);
        }
        dampOn = s.highCutHz < 19900.0f;   // 20 kHz = damping off
        for (int k = 0; k < 4; ++k) diffLen[k] = std::max (1, (int) std::lround (detail::kDiff[k] * detail::kDiffScale[m] * 0.001 * fs * size));
        diffG = detail::kDiffCoef[m];
        preLen = std::max (0, (int) std::lround (std::clamp ((double) s.predelayMs, 0.0, 250.0) * 0.001 * fs));
        for (int k = 0; k < 6; ++k)
        {
            erDl[k] = std::max (1, (int) std::lround (detail::kErL[m][k][0] * 0.001 * fs * size));
            erDr[k] = std::max (1, (int) std::lround (detail::kErL[m][k][0] * detail::kErRShift[k] * 0.001 * fs * size));
            erG[k] = (float) detail::kErL[m][k][1];
        }
        const double bwHz = s.colour == Colour::Clean ? 0.45 * fs : s.colour == Colour::Warm ? 11000.0 : 6500.0;
        for (auto& f : bw) f.set (std::min (bwHz, 0.45 * fs), fs);
        for (auto& f : bw2) f.set (std::min (bwHz, 0.45 * fs), fs);
        colourOn = s.colour != Colour::Clean;
        for (auto& f : hp) f.set (std::clamp ((double) s.lowCutHz, 10.0, 1000.0), fs);
        modInc = dsp::twoPi * std::clamp ((double) s.modRate, 0.05, 10.0) / fs;
        const double depthMul = s.colour == Colour::Dark ? 1.5 : 1.0;
        modDepth = std::clamp ((double) s.modDepth, 0.0, 1.0) * depthMul * 0.0025 * fs * (s.mode == Mode::Plate ? 0.5 : 1.0);
        earlyG = std::clamp (s.early, 0.0f, 1.0f);
        width = std::clamp (s.width, 0.0f, 1.5f);
    }

    double modDepthMax() const { return 0.0025 * 1.5 * fs; }

    void tick (float x, float& outL, float& outR)
    {
        // predelay
        pre.push (x);
        float v = preLen > 0 ? pre.tap (preLen - 1) : x;
        if (colourOn) v = bw[0].lp (v);
        // early reflections
        er.push (v);
        float eL = 0, eR = 0;
        for (int k = 0; k < 6; ++k) { eL += erG[k] * er.tap (erDl[k] - 1); eR += erG[k] * er.tap (erDr[k] - 1); }
        // input diffusion
        for (int k = 0; k < 4; ++k)
        {
            const float d = diff[k].tap (diffLen[k] - 1);
            const float w = v + diffG * d;
            diff[k].push (w);
            v = d - diffG * w;
        }
        // FDN
        float o[kN];
        phase += modInc; if (phase > dsp::twoPi) phase -= dsp::twoPi;
        for (int k = 0; k < kN; ++k)
        {
            const double mod = modDepth * std::sin (phase * (0.73 + 0.11 * k) + 0.9 * k);
            float y = lines[k].read (baseLen[k] - 1.0 + mod);   // delay = baseLen (read(d) is d + 1 samples old)
            // two-band decay: high band gHi, low band gLo; then loop damping
            const float lo = lowSplit[k].lp (y);   // first-order shelf: DC gain gLo, high gain gHi
            y = gHi[k] * (y - lo) + gLo[k] * lo;
            o[k] = dampOn ? loopLp[k].lp (y) : y;
        }
        float sum = 0; for (int k = 0; k < kN; ++k) sum += o[k];
        const float h = 2.0f / kN * sum;
        float lL = 0, lR = 0;
        for (int k = 0; k < kN; ++k)
        {
            lines[k].push (o[k] - h + (k % 2 == 0 ? v : -v) * 0.5f);
            lL += detail::kOutL[k] * o[k]; lR += detail::kOutR[k] * o[k];
        }
        lL *= 0.35f; lR *= 0.35f;
        // early/late balance (equal-power-ish), low cut, colour, width
        const float ge = earlyG, gl = 1.0f - 0.5f * earlyG;
        float wl = ge * 0.6f * eL + gl * lL, wr = ge * 0.6f * eR + gl * lR;
        wl -= hp[0].lp (wl); wr -= hp[1].lp (wr);
        if (colourOn) { wl = bw2[0].lp (wl); wr = bw2[1].lp (wr); }
        const float mid = 0.5f * (wl + wr), side = 0.5f * (wl - wr) * width;
        outL = mid + side; outR = mid - side;
    }

    double fs = 48000.0;
    std::array<detail::Line, kN> lines;
    std::array<detail::Line, 4> diff;
    detail::Line pre, er;
    std::array<detail::OnePole, kN> lowSplit, lowSplit2, loopLp;
    std::array<detail::OnePole, 2> bw, bw2, hp;
    double baseLen[kN] {}, phase = 0, modInc = 0, modDepth = 0;
    float gHi[kN] {}, gLo[kN] {}, diffG = 0.7f, erG[6] {}, earlyG = 0.5f, width = 1.0f, mixS = -1.0f;
    int diffLen[4] {}, preLen = 0, erDl[6] {}, erDr[6] {};
    bool colourOn = false, dampOn = true;
};
} // namespace xaza::crv
