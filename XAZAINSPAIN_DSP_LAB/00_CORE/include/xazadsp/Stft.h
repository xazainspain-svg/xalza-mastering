// XazaDSP Core - STFT / weighted overlap-add engine (single channel).
#pragma once
#include "Fft.h"

namespace xaza::dsp
{
/** Streaming STFT with sqrt-Hann analysis and synthesis windows (WOLA).
    With an identity callback the output is the input delayed by exactly fftSize samples
    (perfect reconstruction for hop = fftSize / 2^k, k >= 1). The callback receives fftSize/2+1 bins
    and may modify them in place. No allocation after prepare(). */
class Stft
{
public:
    using Complex = std::complex<double>;

    void prepare (int fftSize, int hopSize)
    {
        N = isPowerOfTwo (fftSize) ? fftSize : nextPowerOfTwo (fftSize);
        hop = std::clamp (hopSize, 1, N);
        fft.prepare (N);
        win = window::hann (N, true);
        for (auto& v : win) v = std::sqrt (v);
        // normalisation: sum over overlapping frames of w_a * w_s = sum of hann shifted by hop
        std::vector<double> acc ((size_t) N, 0.0);
        for (int off = 0; off < N; off += hop)
            for (int i = 0; i < N; ++i) acc[(size_t) ((i + off) % N)] += win[(size_t) i] * win[(size_t) i];
        norm = 1.0 / acc[0];
        inRing.assign ((size_t) N, 0.0);
        outRing.assign ((size_t) N, 0.0);
        frame.assign ((size_t) N, 0.0);
        bins.assign ((size_t) (N / 2 + 1), {});
        reset();
    }

    void reset()
    {
        std::fill (inRing.begin(), inRing.end(), 0.0);
        std::fill (outRing.begin(), outRing.end(), 0.0);
        w = r = count = 0;
    }

    int latency() const noexcept { return N; }
    int fftSize() const noexcept { return N; }
    int numBins() const noexcept { return N / 2 + 1; }

    template <typename Callback>
    void process (const float* in, float* out, int n, Callback&& cb)
    {
        for (int i = 0; i < n; ++i)
        {
            inRing[(size_t) w] = in[i];
            w = (w + 1) % N;
            const double y = outRing[(size_t) r];
            outRing[(size_t) r] = 0.0;
            r = (r + 1) % N;
            if (++count == hop)
            {
                count = 0;
                for (int k = 0; k < N; ++k) frame[(size_t) k] = inRing[(size_t) ((w + k) % N)] * win[(size_t) k];
                fft.forwardReal (frame.data(), bins.data());
                cb (bins.data(), numBins());
                fft.inverseReal (bins.data(), frame.data());
                for (int k = 0; k < N; ++k) outRing[(size_t) ((r + k) % N)] += frame[(size_t) k] * win[(size_t) k] * norm;
            }
            out[i] = (float) y;
        }
    }

private:
    int N = 0, hop = 0, w = 0, r = 0, count = 0;
    double norm = 1.0;
    Fft fft;
    std::vector<double> win, inRing, outRing, frame;
    std::vector<Complex> bins;
};
} // namespace xaza::dsp
