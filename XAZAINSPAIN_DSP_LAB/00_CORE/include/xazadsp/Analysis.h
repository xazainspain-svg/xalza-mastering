// XazaDSP Core - transient detection, resonance detection, psychoacoustic scales.
#pragma once
#include "Dynamics.h"
#include <complex>

namespace xaza::dsp
{
/** Transient detector: difference between a fast and a slow peak envelope (dB).
    Returns >= 0 dB "transient amount"; 0 on steady-state signals. */
class TransientDetector
{
public:
    void prepare (double sampleRate)
    {
        fast.prepare (sampleRate, 0.0005, 0.030);
        slow.prepare (sampleRate, 0.020, 0.300);
    }
    void reset() { fast.reset(); slow.reset(); }
    double process (double x) noexcept
    {
        const double f = fast.process (x), s = slow.process (x);
        return s > 1.0e-9 ? std::max (0.0, gainToDb (f / s)) : 0.0;
    }
private:
    PeakEnvelope fast, slow;
};

namespace psycho
{
    /** Bark (Traunmueller 1990). */
    inline double hzToBark (double f) noexcept { return 26.81 * f / (1960.0 + f) - 0.53; }
    /** ERB-rate (Glasberg & Moore 1990). */
    inline double hzToErbRate (double f) noexcept { return 21.4 * std::log10 (1.0 + 0.00437 * f); }
    inline double erbBandwidth (double f) noexcept { return 24.7 * (4.37e-3 * f + 1.0); }
    /** Threshold in quiet, dB SPL (Terhardt 1979). */
    inline double thresholdInQuietDb (double f) noexcept
    {
        const double k = std::max (f, 20.0) / 1000.0;
        return 3.64 * std::pow (k, -0.8) - 6.5 * std::exp (-0.6 * (k - 3.3) * (k - 3.3)) + 1.0e-3 * k * k * k * k;
    }
    /** Two-slope spreading function in dB vs Bark distance (Schroeder et al. 1979). */
    inline double spreadingDb (double dz) noexcept
    {
        const double t = dz + 0.474;
        return 15.81 + 7.5 * t - 17.5 * std::sqrt (1.0 + t * t);
    }
} // namespace psycho

/** Resonance detector over a magnitude spectrum: a bin is a resonance when it is a local maximum that exceeds
    a fractional-octave smoothed version of the spectrum by more than thresholdDb. Writes up to maxOut results. */
struct Resonance { double freq; double excessDb; };

inline int detectResonances (const double* magDb, int numBins, double sampleRate, int fftSize,
                             double smoothingOctaves, double thresholdDb, double minHz, double maxHz,
                             Resonance* out, int maxOut, double* scratch) noexcept
{
    const double binHz = sampleRate / fftSize;
    // fractional-octave smoothing in the power domain (scratch = smoothed dB)
    for (int k = 1; k < numBins; ++k)
    {
        const double f = k * binHz, r = std::pow (2.0, smoothingOctaves * 0.5);
        const int lo = std::max (1, (int) std::floor (f / r / binHz)), hi = std::min (numBins - 1, (int) std::ceil (f * r / binHz));
        double p = 0.0;
        for (int j = lo; j <= hi; ++j) p += std::pow (10.0, magDb[j] / 10.0);
        scratch[k] = powerToDb (p / (hi - lo + 1));
    }
    scratch[0] = magDb[0];
    int count = 0;
    for (int k = 2; k < numBins - 1 && count < maxOut; ++k)
    {
        const double f = k * binHz;
        if (f < minHz || f > maxHz) continue;
        if (magDb[k] >= magDb[k - 1] && magDb[k] > magDb[k + 1])
        {
            const double excess = magDb[k] - scratch[k];
            if (excess > thresholdDb)
            {
                // parabolic interpolation of the peak frequency
                const double a = magDb[k - 1], b = magDb[k], c = magDb[k + 1];
                const double den = a - 2 * b + c;
                const double d = std::abs (den) > 1.0e-12 ? 0.5 * (a - c) / den : 0.0;
                out[count++] = { (k + d) * binHz, excess };
            }
        }
    }
    return count;
}
} // namespace xaza::dsp
