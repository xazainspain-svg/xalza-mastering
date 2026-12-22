// XAZA SPECTRUM ANALYZER (catalogue 059) - DSP. C++20, no JUCE.
//
// Engine (audio thread): the signal passes untouched (latency 0, bit exact); samples are copied into a lock-free
//   single-producer / single-consumer ring that the analyzer reads on another thread (editor timer).
// Analyzer (any thread, deterministic, used by the tests directly):
//   frames of N samples (4096 .. 32768) every N/4, periodic Hann window, real FFT
//   bin power p_k = |X_k|^2 * (2 / (N * cg))^2, cg = mean of the window: a sine of amplitude A on a bin reads A^2
//   (0 dBFS = full-scale sine, as on peak meters); channel: L, R, Mid (L+R)/2, Side (L-R)/2, or Max(L, R) per bin
//   averaging: exponential over Average ms (per frame), or none; peak hold (max of the averaged spectrum);
//   integrated: mean of all frames since reset (long-term spectrum)
//   curve(f): smoothing 1/b octave = mean power of the bins in [f 2^(-1/2b), f 2^(1/2b)] (linear interpolation between
//   the two nearest bins when the window holds none); "Off" = maximum of the bins between neighbouring display points
//   display slope: + slope * log2(f / 1 kHz) dB
//   peak readout: local maximum near f, quadratic interpolation of the dB values of 3 bins (frequency and level)
#pragma once
#include "xazadsp/XazaDSP.h"
#include <array>
#include <atomic>
#include <complex>
#include <vector>

namespace xaza::spec
{
using namespace xaza::dsp;

enum class Channel { Mid = 0, Side = 1, Left = 2, Right = 3, MaxLR = 4 };

/** Lock-free SPSC ring for two channels (audio thread writes, one reader). */
class Capture
{
public:
    static constexpr int size = 1 << 17;
    Capture() : l ((size_t) size, 0.0f), r ((size_t) size, 0.0f) {}
    void write (const float* a, const float* b, int n) noexcept
    {
        int w = wr.load (std::memory_order_relaxed);
        for (int i = 0; i < n; ++i) { l[(size_t) w] = a[i]; r[(size_t) w] = b != nullptr ? b[i] : a[i]; w = (w + 1) & (size - 1); }
        total.fetch_add ((long long) n, std::memory_order_relaxed);
        wr.store (w, std::memory_order_release);
    }
    /** Copies everything written since the last call (at most size - 1 samples; older samples are skipped). */
    template <typename Fn> void read (Fn&& consume)
    {
        const long long t = total.load (std::memory_order_acquire);
        long long avail = t - consumed;
        if (avail <= 0) return;
        if (avail > size - 4096) { consumed = t - (size - 4096); avail = size - 4096; }
        int pos = (int) (consumed & (size - 1));
        while (avail > 0)
        {
            const int n = (int) std::min<long long> (avail, size - pos);
            consume (l.data() + pos, r.data() + pos, n);
            avail -= n; consumed += n; pos = (pos + n) & (size - 1);
        }
    }
private:
    std::vector<float> l, r;
    std::atomic<int> wr { 0 };
    std::atomic<long long> total { 0 };
    long long consumed = 0;
};

class Engine
{
public:
    Capture capture;
    std::atomic<float> inputPeakDb { -120.0f };
    std::atomic<double> sampleRate { 48000.0 };

    void prepare (double fs, int numChannels) { sampleRate.store (fs); channels = std::clamp (numChannels, 1, 2); }

    /** Pass-through: the buffer is not modified. */
    void process (float* const* ch, int n) noexcept
    {
        capture.write (ch[0], channels > 1 ? ch[1] : nullptr, n);
        float pk = 0.0f;
        for (int c = 0; c < channels; ++c) for (int i = 0; i < n; ++i) pk = std::max (pk, std::abs (ch[c][i]));
        inputPeakDb.store ((float) gainToDb (pk, -120.0), std::memory_order_relaxed);
    }
private:
    int channels = 2;
};

struct Readout { double freqHz = 0.0, levelDb = -200.0; };

class Analyzer
{
public:
    void prepare (double sampleRate, int fftSize)
    {
        fs = sampleRate;
        N = std::clamp (fftSize, 1024, 65536);
        fft.prepare (N);
        win = window::hann (N, true);
        double cg = 0.0; for (double v : win) cg += v; cg /= N;
        scale = std::pow (2.0 / (N * cg), 2.0);
        hl.assign ((size_t) N, 0.0); hr.assign ((size_t) N, 0.0);
        buf.assign ((size_t) N, 0.0); X.assign ((size_t) N / 2 + 1, {});
        tmp.assign ((size_t) N / 2 + 1, 0.0);
        avg.assign ((size_t) N / 2 + 1, 0.0); peak = avg; integ = avg; scratch2 = avg;
        hop = N / 4;
        reset();
    }
    void reset() noexcept
    {
        std::fill (hl.begin(), hl.end(), 0.0); std::fill (hr.begin(), hr.end(), 0.0);
        std::fill (avg.begin(), avg.end(), 0.0); resetPeak(); resetIntegrated();
        pos = 0; sinceFrame = 0; frames = 0;
    }
    void resetPeak() noexcept { std::fill (peak.begin(), peak.end(), 0.0); }
    void resetIntegrated() noexcept { std::fill (integ.begin(), integ.end(), 0.0); integFrames = 0; }

    void setChannel (Channel c) noexcept { channel = c; }
    /** 0 = no averaging (each frame replaces the last). */
    void setAverageMs (double ms) noexcept { aAvg = ms <= 0.0 ? 0.0 : std::exp (-hop / (fs * ms * 0.001)); }

    int fftSize() const noexcept { return N; }
    double sampleRate() const noexcept { return fs; }
    long long frameCount() const noexcept { return frames; }

    void push (const float* l, const float* r, int n) noexcept
    {
        for (int i = 0; i < n; ++i)
        {
            hl[(size_t) pos] = l[i]; hr[(size_t) pos] = r != nullptr ? r[i] : l[i];
            if (++pos >= N) pos = 0;
            if (++sinceFrame >= hop) { sinceFrame = 0; frame(); }
        }
    }

    enum class Curve { Average, Peak, Integrated };

    /** Level in dB at f for the chosen curve, smoothing 1/octaveFraction octave (0 = off: max of the bins in
        [fLo, fHi], the span between neighbouring display points), plus slope dB/oct around 1 kHz. */
    double level (Curve which, double f, double octaveFraction, double slopeDbOct, double fLo = 0.0, double fHi = 0.0) const noexcept
    {
        const auto& P = which == Curve::Average ? avg : (which == Curve::Peak ? peak : integ);
        const double norm = which == Curve::Integrated ? (integFrames > 0 ? 1.0 / integFrames : 0.0) : 1.0;
        const double binHz = fs / N;
        double lo, hi;
        if (octaveFraction > 0.0) { lo = f * std::exp2 (-0.5 / octaveFraction); hi = f * std::exp2 (0.5 / octaveFraction); }
        else { lo = fLo > 0.0 ? fLo : f; hi = fHi > 0.0 ? fHi : f; }
        const int k0 = std::max (1, (int) std::ceil (lo / binHz)), k1 = std::min (N / 2, (int) std::floor (hi / binHz));
        double p;
        if (k1 >= k0)
        {
            if (octaveFraction > 0.0) { double s = 0.0; for (int k = k0; k <= k1; ++k) s += P[(size_t) k]; p = s / (k1 - k0 + 1); }
            else { p = 0.0; for (int k = k0; k <= k1; ++k) p = std::max (p, P[(size_t) k]); }
        }
        else
        {
            const double kf = std::clamp (f / binHz, 1.0, N / 2.0 - 1.0);
            const int k = (int) kf; const double fr = kf - k;
            p = P[(size_t) k] + fr * (P[(size_t) k + 1] - P[(size_t) k]);
        }
        return powerToDb (p * norm, -200.0) + slopeDbOct * std::log2 (f / 1000.0);
    }

    /** Local maximum of the averaged spectrum within +-searchBins of f, refined with the Hann two-bin estimator:
        alpha = |X_n| / |X_k| (n = larger neighbour), offset d = (2 alpha - 1) / (alpha + 1),
        level = |X_k| / |W(d)| with W(d) = sinc(d) / (1 - d^2), the Hann kernel normalised to 1 at d = 0. */
    Readout peakNear (double f, int searchBins = 3) const noexcept
    {
        const double binHz = fs / N;
        const int c = (int) std::lround (f / binHz);
        int best = std::clamp (c, 2, N / 2 - 2);
        for (int k = std::max (2, c - searchBins); k <= std::min (N / 2 - 2, c + searchBins); ++k) if (avg[(size_t) k] > avg[(size_t) best]) best = k;
        const double pk = avg[(size_t) best], pl = avg[(size_t) best - 1], pr = avg[(size_t) best + 1];
        if (pk <= 0.0) return { best * binHz, -300.0 };
        const bool right = pr >= pl;
        const double alpha = std::sqrt ((right ? pr : pl) / pk);
        const double d = std::clamp ((2.0 * alpha - 1.0) / (alpha + 1.0), 0.0, 0.5);
        const double w = d < 1.0e-9 ? 1.0 : (std::sin (pi * d) / (pi * d)) / (1.0 - d * d);
        return { (best + (right ? d : -d)) * binHz, powerToDb (pk, -300.0) - 20.0 * std::log10 (w) };
    }

private:
    void frame() noexcept
    {
        ++frames;
        auto spectrum = [this] (const std::vector<double>& h, std::vector<double>& out, double gainL, const std::vector<double>* h2, double gainR)
        {
            for (int i = 0; i < N; ++i)
            {
                const size_t idx = (size_t) ((pos + i) % N);   // oldest first
                double v = gainL * h[idx];
                if (h2 != nullptr) v += gainR * (*h2)[idx];
                buf[(size_t) i] = v * win[(size_t) i];
            }
            fft.forwardReal (buf.data(), X.data());
            for (int k = 0; k <= N / 2; ++k) out[(size_t) k] = std::norm (X[(size_t) k]) * scale;
        };
        switch (channel)
        {
            case Channel::Mid:   spectrum (hl, tmp, 0.5, &hr, 0.5); break;
            case Channel::Side:  spectrum (hl, tmp, 0.5, &hr, -0.5); break;
            case Channel::Left:  spectrum (hl, tmp, 1.0, nullptr, 0.0); break;
            case Channel::Right: spectrum (hr, tmp, 1.0, nullptr, 0.0); break;
            case Channel::MaxLR:
            {
                std::vector<double>& t2 = scratch2;
                spectrum (hl, tmp, 1.0, nullptr, 0.0);
                spectrum (hr, t2, 1.0, nullptr, 0.0);
                for (size_t k = 0; k < tmp.size(); ++k) tmp[k] = std::max (tmp[k], t2[k]);
                break;
            }
        }
        for (size_t k = 0; k < tmp.size(); ++k)
        {
            avg[k] = tmp[k] + aAvg * (avg[k] - tmp[k]);
            peak[k] = std::max (peak[k], avg[k]);
            integ[k] += tmp[k];
        }
        ++integFrames;
    }

    double fs = 48000.0, scale = 1.0, aAvg = 0.0;
    int N = 8192, hop = 2048, pos = 0, sinceFrame = 0;
    long long frames = 0, integFrames = 0;
    Channel channel = Channel::Mid;
    Fft fft;
    std::vector<double> win, hl, hr, buf, tmp, avg, peak, integ, scratch2;
    std::vector<std::complex<double>> X;
};
} // namespace xaza::spec
