// XAZA TRANSIENT SHAPER (catalogue 023) - DSP engine. C++20, no JUCE, no allocation in process(). Latency 0.
// Level-independent transient shaping: the gain depends on ratios of envelopes, never on the absolute level.
//   detector d = |x| (stereo: max of |L|, |R| when linked), optionally high-passed ("Focus"), then a 15 ms sliding
//            maximum: steady tones down to ~33 Hz give a ripple-free level, onsets still pass instantly
//   attack:  A = 20 log10 (E_fast / E_slowAttack)    >= 0 at onsets, 0 on steady signals
//            E_fast: instant attack, release 5 ms; E_slowAttack: attack = Attack Time, release 5 ms
//   sustain: S = 20 log10 (E_longRelease / E_fast)   >= 0 in decaying tails, 0 on steady signals
//            E_longRelease: instant attack, release = Sustain Time (instant attacks: a sustain boost never
//            lands on the onset of the next hit)
//   gain dB = clamp (attack% * A + sustain% * S, -Range, +Range); rises smoothed by a 0.1 ms one-pole, falls follow
//            at once (a boost never overshoots the onset that ends it)
//   output = dry + mix * (x * gain - dry), x output gain. Delta = x * gain - x.
#pragma once
#include "xazadsp/XazaDSP.h"
#include <array>
#include <atomic>

namespace xaza::transient
{
using namespace xaza::dsp;

struct Params
{
    double attack = 0.0;          // -1 .. +1 (-100 % .. +100 %)
    double sustain = 0.0;         // -1 .. +1
    double attackTimeMs = 10.0;   // 1 .. 50: how long an onset counts as "attack"
    double sustainTimeMs = 300.0; // 30 .. 2000: how long a tail counts as "sustain"
    double rangeDb = 12.0;        // 3 .. 24: maximum boost / cut
    double focusHz = 0.0;         // 0 = off, else 20 .. 500 Hz high-pass on the detector only
    double link = 1.0;            // 0 .. 1
    double mix = 1.0;
    bool delta = false;
    double outputDb = 0.0;        // -24 .. +12
};

struct Meters
{
    std::atomic<float> inputPeakDb { -120.0f }, outputPeakDb { -120.0f };
    std::atomic<float> gainMinDb { 0.0f }, gainMaxDb { 0.0f };   // per block
};

/** Lock-free ring of the applied gain (dB, decimated) and the detector level for the editor's scrolling view. */
struct History
{
    static constexpr int size = 2048;
    std::array<std::atomic<float>, size> gainDb {}, levelDb {};
    std::atomic<int> write { 0 };
};

class Engine
{
public:
    Meters meters;
    History history;

    void prepare (double sampleRate, int /*maximumBlock*/, int numChannels)
    {
        fs = sampleRate;
        channels = std::clamp (numChannels, 1, 2);
        smMix.prepare (fs, 0.02, p.mix);
        smOut.prepare (fs, 0.02, p.outputDb);
        smAttack.prepare (fs, 0.02, p.attack);
        smSustain.prepare (fs, 0.02, p.sustain);
        smRange.prepare (fs, 0.02, p.rangeDb);
        aGain = timeConstantCoeff (0.0001, fs);
        for (auto& m : peakHold) m.prepare (std::max (1, (int) std::lround (0.015 * fs)));
        histDecim = std::max (1, (int) std::lround (fs / 1000.0));   // one history point per ms
        appliedFocus = -1.0;
        snapParams (p);
        reset();
    }

    void reset()
    {
        for (auto& c : st) c = {};
        for (auto& b : hpf) b.reset();
        for (auto& m : peakHold) m.reset();
    }

    int latency() const noexcept { return 0; }

    void setParams (const Params& np) noexcept
    {
        p = np;
        smMix.setTarget (std::clamp (p.mix, 0.0, 1.0));
        smOut.setTargetDb (std::clamp (p.outputDb, -24.0, 12.0));
        smAttack.setTarget (std::clamp (p.attack, -1.0, 1.0));
        smSustain.setTarget (std::clamp (p.sustain, -1.0, 1.0));
        smRange.setTarget (std::clamp (p.rangeDb, 3.0, 24.0));
        cFastR = timeConstantCoeff (0.005, fs);
        cSlowA = timeConstantCoeff (std::clamp (p.attackTimeMs, 1.0, 50.0) * 0.001, fs);
        cLongR = timeConstantCoeff (std::clamp (p.sustainTimeMs, 30.0, 2000.0) * 0.001, fs);
        const double hz = p.focusHz >= 20.0 ? std::min (p.focusHz, 500.0) : 0.0;
        if (hz < appliedFocus || hz > appliedFocus)
        {
            if (hz > 0.0) { const auto k = designBiquad (FilterType::HighPass, fs, hz, 0.7071067811865476); for (auto& b : hpf) b.setCoeffs (k); }
            appliedFocus = hz;
        }
    }

    void snapParams (const Params& np) noexcept
    {
        setParams (np);
        smMix.snap (std::clamp (np.mix, 0.0, 1.0)); smOut.snapDb (std::clamp (np.outputDb, -24.0, 12.0));
        smAttack.snap (std::clamp (np.attack, -1.0, 1.0)); smSustain.snap (std::clamp (np.sustain, -1.0, 1.0)); smRange.snap (std::clamp (np.rangeDb, 3.0, 24.0));
    }

    /** In-place stereo (or mono: ch[1] may be null). */
    void process (float* const* ch, int n) noexcept
    {
        ScopedNoDenormals noDenormals;
        float inPk = 0.0f, outPk = 0.0f;
        double gMin = 0.0, gMax = 0.0;
        for (int c = 0; c < channels; ++c) { sanitize (ch[c], n); for (int i = 0; i < n; ++i) inPk = std::max (inPk, std::abs (ch[c][i])); }
        const double link = channels == 2 ? std::clamp (p.link, 0.0, 1.0) : 0.0;
        const bool focus = appliedFocus > 0.0;

        for (int i = 0; i < n; ++i)
        {
            const double atk = smAttack.next(), sus = smSustain.next(), range = smRange.next(), mix = smMix.next(), outG = smOut.next();
            double d[2] { 0.0, 0.0 };
            for (int c = 0; c < channels; ++c)
            {
                const double x = ch[c][i];
                d[c] = std::abs (focus ? hpf[(size_t) c].process (x) : x);
            }
            if (channels == 2 && link > 0.0) { const double m = std::max (d[0], d[1]); d[0] += link * (m - d[0]); d[1] += link * (m - d[1]); }
            double levelMax = 0.0;
            for (int c = 0; c < channels; ++c)
            {
                auto& s = st[(size_t) c];
                const double v = -peakHold[(size_t) c].process (-d[c]);   // sliding maximum
                s.fast = v > s.fast ? v : v + cFastR * (s.fast - v);
                s.slow = v + (v > s.slow ? cSlowA : cFastR) * (s.slow - v);
                s.longR = v > s.longR ? v : v + cLongR * (s.longR - v);
                constexpr double floor = 1.0e-7;   // -140 dBFS: below this the ratios are not meaningful
                double target = 0.0;
                if (s.longR > floor)
                {
                    const double A = std::max (0.0, gainToDb ((s.fast + floor) / (s.slow + floor)));
                    const double S = std::max (0.0, gainToDb ((s.longR + floor) / (s.fast + floor)));
                    target = std::clamp (atk * A + sus * S, -range, range);
                }
                s.gainDb = target < s.gainDb ? target : target + aGain * (s.gainDb - target);
                levelMax = std::max (levelMax, s.fast);
                const double x = ch[c][i];
                const double wet = x * dbToGain (s.gainDb);
                const double y = (p.delta ? wet - x : x + mix * (wet - x)) * outG;
                ch[c][i] = (float) y;
                outPk = std::max (outPk, std::abs ((float) y));
                gMin = std::min (gMin, s.gainDb); gMax = std::max (gMax, s.gainDb);
            }
            if (++histCount >= histDecim)
            {
                histCount = 0;
                const int w = history.write.load (std::memory_order_relaxed);
                const double g = std::abs (st[0].gainDb) >= std::abs (st[1].gainDb) || channels == 1 ? st[0].gainDb : st[1].gainDb;
                history.gainDb[(size_t) w].store ((float) g, std::memory_order_relaxed);
                history.levelDb[(size_t) w].store ((float) gainToDb (levelMax, -120.0), std::memory_order_relaxed);
                history.write.store ((w + 1) & (History::size - 1), std::memory_order_release);
            }
        }
        meters.inputPeakDb.store ((float) gainToDb (inPk, -120.0));
        meters.outputPeakDb.store ((float) gainToDb (outPk, -120.0));
        meters.gainMinDb.store ((float) gMin);
        meters.gainMaxDb.store ((float) gMax);
    }

private:
    struct ChannelState { double fast = 0, slow = 0, longR = 0, gainDb = 0; };
    double fs = 48000.0, aGain = 0, cFastR = 0, cSlowA = 0, cLongR = 0, appliedFocus = -1.0;
    int channels = 2, histDecim = 48, histCount = 0;
    Params p;
    std::array<ChannelState, 2> st {};
    std::array<Biquad, 2> hpf;
    std::array<MovingMin, 2> peakHold;
    LinearSmoother smMix, smAttack, smSustain, smRange;
    GainSmoother smOut;
};
} // namespace xaza::transient
