// XazaDSP Core - FIR design (linear and minimum phase) and direct-form FIR filter.
#pragma once
#include "Fft.h"

namespace xaza::dsp
{
/** Kaiser-windowed sinc kernel value. t in samples of the rate where cutoff fc is given
    relative to Nyquist (fc = 1 -> Nyquist). half = half support. */
inline double kaiserSinc (double t, double fc, double half, double beta) noexcept
{
    if (std::abs (t) >= half) return 0.0;
    const double x = pi * fc * t;
    const double s = std::abs (x) < 1.0e-12 ? 1.0 : std::sin (x) / x;
    const double r = t / half;
    return fc * s * besselI0 (beta * std::sqrt (std::max (0.0, 1.0 - r * r))) / besselI0 (beta);
}

namespace fir
{
    /** Linear-phase low-pass, odd or even length, unity DC gain. cutoff relative to Nyquist (0..1). */
    inline std::vector<double> lowpass (int numTaps, double cutoff, double beta)
    {
        std::vector<double> h ((size_t) numTaps);
        const double centre = 0.5 * (numTaps - 1), half = 0.5 * (numTaps + 1);
        double sum = 0.0;
        for (int i = 0; i < numTaps; ++i) sum += h[(size_t) i] = kaiserSinc (i - centre, cutoff, half, beta);
        for (auto& v : h) v /= sum;
        return h;
    }

    /** Linear-phase high-pass by spectral inversion (numTaps must be odd). */
    inline std::vector<double> highpass (int numTaps, double cutoff, double beta)
    {
        auto h = lowpass (numTaps | 1, cutoff, beta);
        for (auto& v : h) v = -v;
        h[h.size() / 2] += 1.0;
        return h;
    }

    /** Minimum-phase version with the same magnitude response (homomorphic / real cepstrum method).
        fftFactor controls the cepstral aliasing (8 is plenty for <= 512 taps). */
    inline std::vector<double> minimumPhase (const std::vector<double>& h, int fftFactor = 16)
    {
        const int n = (int) h.size();
        const int N = nextPowerOfTwo (n * fftFactor);
        Fft fft (N);
        std::vector<std::complex<double>> X ((size_t) N);
        for (int i = 0; i < N; ++i) X[(size_t) i] = i < n ? h[(size_t) i] : 0.0;
        fft.forward (X.data());
        for (auto& v : X) v = std::log (std::max (std::abs (v), 1.0e-12));   // log magnitude (real)
        fft.inverse (X.data());                                               // real cepstrum
        // fold: keep c[0], double positive quefrencies, drop negative ones
        for (int i = 1; i < N / 2; ++i) X[(size_t) i] *= 2.0;
        for (int i = N / 2 + 1; i < N; ++i) X[(size_t) i] = 0.0;
        fft.forward (X.data());
        for (auto& v : X) v = std::exp (v);
        fft.inverse (X.data());
        std::vector<double> out ((size_t) n);
        for (int i = 0; i < n; ++i) out[(size_t) i] = X[(size_t) i].real();
        return out;
    }

    /** Magnitude response in dB at f (Hz). */
    inline double magnitudeDb (const std::vector<double>& h, double f, double fs)
    {
        std::complex<double> acc = 0.0;
        for (size_t i = 0; i < h.size(); ++i) acc += h[i] * std::polar (1.0, -twoPi * f / fs * (double) i);
        return gainToDb (std::abs (acc));
    }
} // namespace fir

/** Direct-form FIR with a doubled ring buffer (contiguous window, no modulo in the inner loop). */
class FirFilter
{
public:
    void setKernel (const std::vector<double>& h)
    {
        k.assign (h.rbegin(), h.rend());   // reversed: k[0] multiplies the oldest sample
        len = (int) k.size();
        hist.assign ((size_t) (2 * len), 0.0);
        pos = 0;
    }
    void reset() { std::fill (hist.begin(), hist.end(), 0.0); pos = 0; }
    double process (double x) noexcept
    {
        hist[(size_t) pos] = hist[(size_t) (pos + len)] = x;
        pos = (pos + 1) % len;
        const double* w = hist.data() + pos;
        double acc = 0.0;
        for (int j = 0; j < len; ++j) acc += w[j] * k[(size_t) j];
        return acc;
    }
private:
    std::vector<double> k, hist;
    int len = 0, pos = 0;
};
} // namespace xaza::dsp
