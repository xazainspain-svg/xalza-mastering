// XazaDSP Core - linear-phase polyphase oversampler with integer latency.
#pragma once
#include "Fir.h"

namespace xaza::dsp
{
/** Polyphase Kaiser-sinc interpolator / decimator. Linear phase, integer latency (taps - 1 base samples),
    so latency-compensated dry paths align exactly (no comb filtering in parallel mix).
    downShift (in oversampled samples) compensates a delay added by the processing between up and down
    (e.g. 1.5 for first-order ADAA); the total latency stays taps - 1.
    factor 1 is valid: up is a pure delay, down a (fractional) delay with the same total latency.
    Real-time safe after prepare(): no allocation if n <= maxBlock. */
class Oversampler
{
public:
    void prepare (int numChannels, int newFactor, int tapsPerPhase, int maxBlock,
                  double cutoff = 1.0, double beta = 10.0, double downShift = 0.0)
    {
        channels = std::max (1, numChannels);
        factor = std::max (1, newFactor);
        taps = std::max (4, tapsPerPhase & ~1);
        const double half = taps * 0.5;

        upC.assign ((size_t) (factor * taps), 0.0f);
        for (int p = 0; p < factor; ++p)
        {
            double sum = 0.0;
            for (int j = 0; j < taps; ++j) sum += kaiserSinc ((double) p / factor - (j - taps / 2 + 1), cutoff, half, beta);
            for (int j = 0; j < taps; ++j)
                upC[(size_t) (p * taps + j)] = (float) (kaiserSinc ((double) p / factor - (j - taps / 2 + 1), cutoff, half, beta) / sum);
        }

        hiLen = factor * taps;
        downC.assign ((size_t) (hiLen - 1), 0.0f);
        double sum = 0.0;
        for (int q = 0; q < hiLen - 1; ++q)
            sum += kaiserSinc ((hiLen / 2 - 1 - q - downShift) / factor, cutoff, half + downShift / factor, beta);
        for (int q = 0; q < hiLen - 1; ++q)
            downC[(size_t) q] = (float) (kaiserSinc ((hiLen / 2 - 1 - q - downShift) / factor, cutoff, half + downShift / factor, beta) / sum);

        downRev.assign (downC.rbegin(), downC.rend());
        inHist.assign ((size_t) channels, std::vector<float> ((size_t) (2 * taps), 0.0f));
        hiHist.assign ((size_t) channels, std::vector<float> ((size_t) (2 * hiLen), 0.0f));
        inPos.assign ((size_t) channels, 0);
        hiPos.assign ((size_t) channels, 0);
        maxN = std::max (1, maxBlock);
        buf.assign ((size_t) channels, std::vector<float> ((size_t) (maxN * factor), 0.0f));
    }

    void reset()
    {
        for (auto& h : inHist) std::fill (h.begin(), h.end(), 0.0f);
        for (auto& h : hiHist) std::fill (h.begin(), h.end(), 0.0f);
        std::fill (inPos.begin(), inPos.end(), 0);
        std::fill (hiPos.begin(), hiPos.end(), 0);
    }

    int getFactor() const noexcept { return factor; }
    int getLatency() const noexcept { return taps - 1; }
    int getMaxBlock() const noexcept { return maxN; }

    /** Interpolates n base-rate samples (n <= maxBlock) into the internal buffer; returns it (n * factor samples). */
    float* upsample (int ch, const float* in, int n) noexcept
    {
        auto& h = inHist[(size_t) ch];
        auto& pos = inPos[(size_t) ch];
        float* dst = buf[(size_t) ch].data();
        for (int i = 0; i < n; ++i)
        {
            h[(size_t) pos] = h[(size_t) (pos + taps)] = in[i];
            pos = (pos + 1) % taps;
            const float* x = h.data() + pos;   // oldest .. newest
            for (int p = 0; p < factor; ++p)
            {
                dst[i * factor + p] = dot (x, upC.data() + p * taps, taps);
            }
        }
        return dst;
    }

    float* buffer (int ch) noexcept { return buf[(size_t) ch].data(); }

    /** Decimates the internal buffer (n * factor samples) into n base-rate samples. */
    void downsample (int ch, float* out, int n) noexcept
    {
        auto& h = hiHist[(size_t) ch];
        auto& pos = hiPos[(size_t) ch];
        const float* src = buf[(size_t) ch].data();
        for (int i = 0; i < n; ++i)
        {
            for (int p = 0; p < factor; ++p)
            {
                h[(size_t) pos] = h[(size_t) (pos + hiLen)] = src[i * factor + p];
                pos = (pos + 1) % hiLen;
            }
            // window oldest .. newest (hiLen - 1 samples) against the reversed kernel
            out[i] = dot (h.data() + pos + 1, downRev.data(), hiLen - 1);
        }
    }

private:
    int channels = 1, factor = 1, taps = 32, hiLen = 32, maxN = 1;
    std::vector<float> upC, downC, downRev;
    std::vector<std::vector<float>> inHist, hiHist, buf;
    std::vector<int> inPos, hiPos;
};
} // namespace xaza::dsp
