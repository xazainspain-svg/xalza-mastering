// XAZA ADAPTIVE TONE (catalogue 024) - DSP engine. C++20, no JUCE, no allocation in process().
// Broad minimum-phase tone shaping whose depth follows the programme level (latency 0):
//
//   shape     three filters in series: low shelf "Body", bell "Presence", high shelf "Air" (RBJ, Q 0.707 / 0.8 / 0.707)
//   detector  mean square of the mid signal, one-pole over Speed, in dBFS (sine at full scale = -3 dB RMS)
//   deficit   d = clamp(Reference - level, 0, 30) dB  (how far the programme sits below the reference)
//   depth     k = (1 - Adapt) + Adapt * min(d / 20, 1.5)
//             Adapt 0: static EQ. Adapt 100 %: nothing at or above the reference, full shaping 20 dB below, 1.5x at 30 dB below.
//             (Quiet passages get more body and air: the loudness-compensation idea; the 20 dB scale is HIPOTESIS, see RESEARCH.md)
//   gains     G = Amount * {Body, Presence, Air} * k, recomputed on a fixed 32-sample grid (block-size independent)
//             and glided with a 20 ms one-pole per grid step
//   level     Level Comp: output gain = -(power mean of the response over 64 log-spaced points 20 Hz .. 20 kHz),
//             i.e. the pink-noise power gain (equal energy per octave; INFERIDO as a loudness proxy)
// With all gains exactly 0 the filters are skipped: the output is the input, bit exact.
#pragma once
#include "xazadsp/XazaDSP.h"
#include <array>
#include <atomic>

namespace xaza::atone
{
using namespace xaza::dsp;

struct Params
{
    double amount = 1.0;          // 0 .. 1
    double bodyDb = 3.0;          // -6 .. +9
    double bodyHz = 120.0;        // 40 .. 400
    double presenceDb = 0.0;      // -6 .. +6
    double presenceHz = 2500.0;   // 800 .. 6000
    double airDb = 3.0;           // -6 .. +9
    double airHz = 10000.0;       // 3000 .. 16000
    double adapt = 0.5;           // 0 .. 1
    double referenceDb = -18.0;   // -40 .. 0 dBFS RMS
    double speedMs = 400.0;       // 50 .. 3000
    bool levelComp = true;
    double mix = 1.0;             // 0 .. 1
    bool delta = false;
    double outputDb = 0.0;        // -24 .. 12
};

struct Gains { double body = 0.0, presence = 0.0, air = 0.0; };

inline std::array<BiquadCoeffs, 3> designShape (const Params& p, const Gains& g, double fs) noexcept
{
    const double ny = 0.45 * fs;
    return { designBiquad (FilterType::LowShelf, fs, std::min (p.bodyHz, ny), 0.7071067811865476, g.body),
             designBiquad (FilterType::Bell, fs, std::min (p.presenceHz, ny), 0.8, g.presence),
             designBiquad (FilterType::HighShelf, fs, std::min (p.airHz, ny), 0.7071067811865476, g.air) };
}

/** Response in dB of the shaping filters alone (no level compensation). */
inline double shapeDb (const std::array<BiquadCoeffs, 3>& k, double f, double fs) noexcept
{
    return k[0].magnitudeDb (f, fs) + k[1].magnitudeDb (f, fs) + k[2].magnitudeDb (f, fs);
}

/** Level compensation in dB for a response: minus its power mean over 64 log-spaced points 20 Hz .. 20 kHz
    (= the power gain for pink noise in that band, equal energy per octave). */
inline double levelCompDb (const std::array<BiquadCoeffs, 3>& k, double fs) noexcept
{
    const double hi = std::min (20000.0, 0.45 * fs);
    double s = 0.0;
    for (int i = 0; i < 64; ++i) s += std::pow (10.0, 0.1 * shapeDb (k, 20.0 * std::pow (hi / 20.0, (i + 0.5) / 64.0), fs));
    return -powerToDb (s / 64.0);
}

class Engine
{
public:
    static constexpr int grid = 32;
    std::atomic<float> levelDb { -120.0f }, deficitDb { 0.0f }, depth { 0.0f }, compDb { 0.0f },
                       bodyNow { 0.0f }, presenceNow { 0.0f }, airNow { 0.0f }, inputPeakDb { -120.0f }, outputPeakDb { -120.0f };

    void prepare (double sampleRate, int numChannels)
    {
        fs = sampleRate;
        channels = std::clamp (numChannels, 1, 2);
        aGlide = timeConstantCoeff (0.02, fs / grid);
        smOut.prepare (fs, 0.02, p.outputDb);
        smMix.prepare (fs, 0.02, p.mix);
        snapParams (p);
        reset();
    }

    void reset() noexcept
    {
        for (auto& c : f) for (auto& b : c) b.reset();
        ms = dbToGain (2.0 * std::clamp (p.referenceDb, -40.0, 0.0));   // start at the reference: no jump at the start
        phase = 0;
        g = target (std::clamp (p.referenceDb, -40.0, 0.0));
        updateFilters();
    }

    void setParams (const Params& np) noexcept
    {
        p = np;
        p.amount = std::clamp (p.amount, 0.0, 1.0);
        p.adapt = std::clamp (p.adapt, 0.0, 1.0);
        p.bodyDb = std::clamp (p.bodyDb, -6.0, 9.0);
        p.presenceDb = std::clamp (p.presenceDb, -6.0, 6.0);
        p.airDb = std::clamp (p.airDb, -6.0, 9.0);
        p.referenceDb = std::clamp (p.referenceDb, -40.0, 0.0);
        aLevel = timeConstantCoeff (std::clamp (p.speedMs, 50.0, 3000.0) * 0.001, fs);
        smOut.setTargetDb (std::clamp (p.outputDb, -24.0, 12.0));
        smMix.setTarget (std::clamp (p.mix, 0.0, 1.0));
    }

    void snapParams (const Params& np) noexcept
    {
        setParams (np);
        smOut.snapDb (std::clamp (np.outputDb, -24.0, 12.0));
        smMix.snap (std::clamp (np.mix, 0.0, 1.0));
        g = target (gainToDb (std::sqrt (ms), -120.0));
        updateFilters();
    }

    const Params& params() const noexcept { return p; }
    Gains currentGains() const noexcept { return g; }
    double currentCompDb() const noexcept { return comp; }

    void process (float* const* ch, int n) noexcept
    {
        ScopedNoDenormals noDenormals;
        float inPk = 0.0f, outPk = 0.0f;
        for (int c = 0; c < channels; ++c) { sanitize (ch[c], n); for (int i = 0; i < n; ++i) inPk = std::max (inPk, std::abs (ch[c][i])); }
        for (int i = 0; i < n; ++i)
        {
            const double m = channels == 2 ? 0.5 * ((double) ch[0][i] + ch[1][i]) : (double) ch[0][i];
            ms = m * m + aLevel * (ms - m * m);
            if (++phase >= grid)
            {
                phase = 0;
                const auto t = target (gainToDb (std::sqrt (ms), -120.0));
                g.body = t.body + aGlide * (g.body - t.body);
                g.presence = t.presence + aGlide * (g.presence - t.presence);
                g.air = t.air + aGlide * (g.air - t.air);
                auto snap0 = [] (double& v, double tv) { if (exactlyEqual (tv, 0.0) && std::abs (v) < 1.0e-4) v = 0.0; };
                snap0 (g.body, t.body); snap0 (g.presence, t.presence); snap0 (g.air, t.air);
                updateFilters();
            }
            const double out = smOut.next(), mx = smMix.next();
            for (int c = 0; c < channels; ++c)
            {
                const double x = ch[c][i];
                double y = x;
                if (active)
                {
                    auto& fc = f[(size_t) c];
                    y = fc[2].process (fc[1].process (fc[0].process (x))) * compGain;
                }
                double o = x + mx * (y - x);
                if (p.delta) o = y - x;
                o *= out;
                ch[c][i] = (float) o;
                outPk = std::max (outPk, std::abs ((float) o));
            }
        }
        const double lv = gainToDb (std::sqrt (ms), -120.0);
        levelDb.store ((float) lv, std::memory_order_relaxed);
        deficitDb.store ((float) std::clamp (p.referenceDb - lv, 0.0, 30.0), std::memory_order_relaxed);
        depth.store ((float) depthFor (lv), std::memory_order_relaxed);
        compDb.store ((float) comp, std::memory_order_relaxed);
        bodyNow.store ((float) g.body, std::memory_order_relaxed);
        presenceNow.store ((float) g.presence, std::memory_order_relaxed);
        airNow.store ((float) g.air, std::memory_order_relaxed);
        inputPeakDb.store ((float) gainToDb (inPk, -120.0));
        outputPeakDb.store ((float) gainToDb (outPk, -120.0));
    }

    double depthFor (double levelDbFs) const noexcept
    {
        const double d = std::clamp (p.referenceDb - levelDbFs, 0.0, 30.0);
        return (1.0 - p.adapt) + p.adapt * std::min (d / 20.0, 1.5);
    }

private:
    Gains target (double levelDbFs) const noexcept
    {
        const double k = p.amount * depthFor (levelDbFs);
        return { p.bodyDb * k, p.presenceDb * k, p.airDb * k };
    }

    void updateFilters() noexcept
    {
        active = ! (exactlyEqual (g.body, 0.0) && exactlyEqual (g.presence, 0.0) && exactlyEqual (g.air, 0.0));
        if (! active)
        {
            if (wasActive) for (auto& c : f) for (auto& b : c) b.reset();
            wasActive = false; comp = 0.0; compGain = 1.0;
            return;
        }
        wasActive = true;
        const auto k = designShape (p, g, fs);
        for (auto& c : f) for (int s = 0; s < 3; ++s) c[(size_t) s].setCoeffs (k[(size_t) s]);
        comp = p.levelComp ? levelCompDb (k, fs) : 0.0;
        compGain = dbToGain (comp);
    }

    double fs = 48000.0, aLevel = 0.0, aGlide = 0.0, ms = 0.0, comp = 0.0, compGain = 1.0;
    int channels = 2, phase = 0;
    bool active = false, wasActive = false;
    Params p;
    Gains g;
    std::array<std::array<Biquad, 3>, 2> f;
    GainSmoother smOut;
    LinearSmoother smMix;
};
} // namespace xaza::atone
