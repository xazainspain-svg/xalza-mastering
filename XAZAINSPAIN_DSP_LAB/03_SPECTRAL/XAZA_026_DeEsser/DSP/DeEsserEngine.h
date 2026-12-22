// XAZA DE-ESSER (catalogue 026) - DSP engine. C++20, no JUCE, no allocation in process().
// Sibilance control with a band-limited detector, three reduction topologies and an optional lookahead:
//
//   detector  d = BP(x) (Split, constant 0 dB peak, Q = Width) or HP2(x) (Wide / Shelf), linked: max over channels
//   envelope  e_band = peak follower of |d| (attack 0.5 ms, release Release); e_full = the same on |x|
//   over      Absolute: dB(e_band) - Threshold        Relative: dB(e_band) - dB(e_full) - Threshold
//             (Relative is level independent: the follower is homogeneous, so e_band/e_full does not change with gain)
//   reduction r = clamp(over * (1 - 1/Ratio), 0, Range) dB
//   Split     y = x + (g - 1) * BP(x)       |H| stays between g and 1 (BP and 1 - BP are power complementary)
//   Wide      y = g * x
//   Shelf     two first-order stages y1 = x + (sqrt(g) - 1) * HP1(x), corner Frequency/2: a minimum-phase high shelf of g
// With r = 0 every topology is exactly the input (bit exact, also with lookahead: delayed input).
// Lookahead (2 ms, fixed latency when on): the audio is delayed and r is replaced by its sliding maximum over the
// lookahead window, smoothed on the way down by a one-pole of lookahead/5 (no step).
#pragma once
#include "xazadsp/XazaDSP.h"
#include <array>
#include <atomic>
#include <vector>

namespace xaza::deess
{
using namespace xaza::dsp;

enum class Mode { Split = 0, Wide = 1, Shelf = 2 };
enum class Detect { Absolute = 0, Relative = 1 };

struct Params
{
    double freqHz = 6500.0;        // 2000 .. 16000
    double widthQ = 1.0;           // 0.5 .. 4 (Split band and detector Q)
    Detect detect = Detect::Relative;
    double thresholdDb = -12.0;    // Absolute: -60 .. 0 dBFS; Relative: -30 .. 0 dB (band level relative to full band)
    double ratio = 4.0;            // 1.5 .. 20
    double rangeDb = 8.0;          // 0 .. 24
    double releaseMs = 60.0;       // 10 .. 300
    Mode mode = Mode::Split;
    bool lookahead = false;
    bool listen = false;           // hear the detector band
    bool delta = false;            // hear what is removed
    double outputDb = 0.0;
};

struct History
{
    static constexpr int size = 2048;
    std::array<std::atomic<float>, size> gainDb {}, bandDb {};
    std::atomic<int> write { 0 };
};

class Engine
{
public:
    History history;
    std::atomic<float> reductionDb { 0.0f }, maxReductionDb { 0.0f }, inputPeakDb { -120.0f }, outputPeakDb { -120.0f };

    static int lookaheadFor (double sampleRate) noexcept { return (int) std::lround (0.002 * sampleRate); }

    void prepare (double sampleRate, int numChannels)
    {
        fs = sampleRate;
        channels = std::clamp (numChannels, 1, 2);
        la = lookaheadFor (fs);
        delay.prepare (2, la);
        slide.prepare (la + 1);
        aAtt = timeConstantCoeff (0.0005, fs);
        aLa = timeConstantCoeff (std::max (1, la) / 5.0 / fs, fs);
        msStep = std::max (1, (int) std::lround (fs / 1000.0));
        smOut.prepare (fs, 0.02, p.outputDb);
        coefFreq = -1.0;
        snapParams (p);
        reset();
    }

    void reset() noexcept
    {
        for (auto& b : det) b.reset();
        for (auto& b : band) b.reset();
        for (auto& b : hp) b.reset();
        for (auto& s : sh) s.x1 = s.y1 = s.x2 = s.y2 = 0.0;
        delay.reset(); slide.reset();
        eBand = eFull = 0.0; redLa = 0.0; msCount = 0; maxRed = 0.0;
    }

    int latency() const noexcept { return p.lookahead ? la : 0; }

    void setParams (const Params& np) noexcept
    {
        p = np;
        p.freqHz = std::clamp (p.freqHz, 2000.0, std::min (16000.0, 0.45 * fs));
        p.widthQ = std::clamp (p.widthQ, 0.5, 4.0);
        p.ratio = std::clamp (p.ratio, 1.5, 20.0);
        p.rangeDb = std::clamp (p.rangeDb, 0.0, 24.0);
        aRel = timeConstantCoeff (std::clamp (p.releaseMs, 10.0, 300.0) * 0.001, fs);
        delay.setDelay (p.lookahead ? la : 0);
        smOut.setTargetDb (std::clamp (p.outputDb, -24.0, 12.0));
        if (! exactlyEqual (coefFreq, p.freqHz) || ! exactlyEqual (coefQ, p.widthQ) || lastMode != p.mode) updateCoeffs();
    }

    void snapParams (const Params& np) noexcept { setParams (np); smOut.snapDb (std::clamp (np.outputDb, -24.0, 12.0)); }

    void process (float* const* ch, int n) noexcept
    {
        ScopedNoDenormals noDenormals;
        float inPk = 0.0f, outPk = 0.0f;
        for (int c = 0; c < channels; ++c) { sanitize (ch[c], n); for (int i = 0; i < n; ++i) inPk = std::max (inPk, std::abs (ch[c][i])); }
        const double thr = p.detect == Detect::Absolute ? std::clamp (p.thresholdDb, -60.0, 0.0) : std::clamp (p.thresholdDb, -30.0, 0.0);
        const double slope = 1.0 - 1.0 / p.ratio;
        for (int i = 0; i < n; ++i)
        {
            // detector (undelayed input)
            double lb = 0.0, lf = 0.0;
            for (int c = 0; c < channels; ++c)
            {
                const double x = ch[c][i];
                lb = std::max (lb, std::abs (det[(size_t) c].process (x)));
                lf = std::max (lf, std::abs (x));
            }
            eBand = lb > eBand ? lb + aAtt * (eBand - lb) : lb + aRel * (eBand - lb);
            eFull = lf > eFull ? lf + aAtt * (eFull - lf) : lf + aRel * (eFull - lf);
            const double bandDb = gainToDb (eBand, -140.0);
            const double over = p.detect == Detect::Absolute ? bandDb - thr : bandDb - gainToDb (eFull, -140.0) - thr;
            double r = (eBand > 1.0e-7 && eFull > relFloor && over > 0.0) ? std::min (p.rangeDb, over * slope) : 0.0;
            if (p.lookahead)
            {
                const double peak = -slide.process (-r);   // sliding maximum over the lookahead window
                redLa = peak > redLa ? peak + aLa * (redLa - peak) : peak;
                r = redLa;
            }
            const double g = r > 0.0 ? dbToGain (-r) : 1.0;
            const double out = smOut.next();
            maxRed = std::max (maxRed, r);
            for (int c = 0; c < channels; ++c)
            {
                const double x = p.lookahead ? (double) delay.process (c, ch[c][i]) : (double) ch[c][i];
                double y;
                if (p.mode == Mode::Split)
                {
                    const double b = band[(size_t) c].process (x);
                    y = p.listen ? b : (r > 0.0 ? x + (g - 1.0) * b : x);
                }
                else if (p.mode == Mode::Wide)
                {
                    const double h = hp[(size_t) c].process (x);
                    y = p.listen ? h : x * g;
                }
                else
                {
                    const double h = hp[(size_t) c].process (x);
                    const double k = std::sqrt (g) - 1.0;
                    auto& s = sh[(size_t) c];
                    const double h1 = s.b0 * (x - s.x1) - s.a1 * s.y1; s.x1 = x; s.y1 = h1;
                    const double y1 = x + k * h1;
                    const double h2 = s.b0 * (y1 - s.x2) - s.a1 * s.y2; s.x2 = y1; s.y2 = h2;
                    y = p.listen ? h : (r > 0.0 ? y1 + k * h2 : x);
                }
                if (p.delta && ! p.listen) y = x - y;
                y *= out;
                ch[c][i] = (float) y;
                outPk = std::max (outPk, std::abs ((float) y));
            }
            if (++msCount >= msStep)
            {
                msCount = 0;
                const int w = history.write.load (std::memory_order_relaxed);
                history.gainDb[(size_t) w].store ((float) -r, std::memory_order_relaxed);
                history.bandDb[(size_t) w].store ((float) (p.detect == Detect::Absolute ? bandDb : bandDb - gainToDb (eFull, -140.0)), std::memory_order_relaxed);
                history.write.store ((w + 1) & (History::size - 1), std::memory_order_release);
            }
        }
        reductionDb.store ((float) -redNow (), std::memory_order_relaxed);
        maxReductionDb.store ((float) -maxRed, std::memory_order_relaxed);
        maxRed = 0.0;
        inputPeakDb.store ((float) gainToDb (inPk, -120.0));
        outputPeakDb.store ((float) gainToDb (outPk, -120.0));
    }

private:
    struct Shelf { double b0 = 1.0, a1 = 0.0, x1 = 0.0, y1 = 0.0, x2 = 0.0, y2 = 0.0; };

    double redNow() const noexcept { return maxRed; }

    void updateCoeffs() noexcept
    {
        coefFreq = p.freqHz; coefQ = p.widthQ;
        const auto bp = designBiquad (FilterType::BandPass, fs, p.freqHz, p.widthQ);
        const auto hi = designBiquad (FilterType::HighPass, fs, p.freqHz, 0.7071067811865476);
        for (int c = 0; c < 2; ++c)
        {
            det[(size_t) c].setCoeffs (p.mode == Mode::Split ? bp : hi);
            band[(size_t) c].setCoeffs (bp);
            hp[(size_t) c].setCoeffs (hi);
        }
        const double k = std::tan (pi * 0.5 * p.freqHz / fs);   // shelf corner one octave below Frequency: ~full reduction above it
        for (auto& s : sh) { s.b0 = 1.0 / (1.0 + k); s.a1 = (k - 1.0) / (k + 1.0); }
        lastMode = p.mode;
    }

    static constexpr double relFloor = 3.1622776601683795e-4;   // -70 dBFS: below this nothing is reduced (no decisions on noise floor)
    double fs = 48000.0, aAtt = 0.0, aRel = 0.0, aLa = 0.0, eBand = 0.0, eFull = 0.0, redLa = 0.0, maxRed = 0.0, coefFreq = -1.0, coefQ = -1.0;
    int channels = 2, la = 96, msStep = 48, msCount = 0;
    Mode lastMode = Mode::Split;
    Params p;
    std::array<Biquad, 2> det, band, hp;
    std::array<Shelf, 2> sh;
    DelayLine delay;
    MovingMin slide;
    GainSmoother smOut;
};
} // namespace xaza::deess
