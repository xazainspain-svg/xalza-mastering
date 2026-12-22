// XazaDSP Core - biquad design (bilinear / RBJ) and processing (TDF-II, double state).
#pragma once
#include "Common.h"
#include <complex>

namespace xaza::dsp
{
enum class FilterType { LowPass, HighPass, BandPass, Notch, AllPass, Bell, LowShelf, HighShelf, Tilt1, LowPass1, HighPass1 };

struct BiquadCoeffs
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;   // a0 normalised to 1

    std::complex<double> response (double freq, double sampleRate) const noexcept
    {
        const auto w = twoPi * freq / sampleRate;
        const std::complex<double> z1 = std::polar (1.0, -w), z2 = z1 * z1;
        return (b0 + b1 * z1 + b2 * z2) / (1.0 + a1 * z1 + a2 * z2);
    }
    double magnitudeDb (double f, double fs) const noexcept { return gainToDb (std::abs (response (f, fs))); }
    double phase (double f, double fs) const noexcept { return std::arg (response (f, fs)); }

    /** Stable when both poles are inside the unit circle (Jury conditions). */
    bool isStable() const noexcept { return std::abs (a2) < 1.0 && std::abs (a1) < 1.0 + a2; }
};

/** Bilinear-transform designs (Bristow-Johnson cookbook for 2nd order, first-order shelves for tilt).
    Q is ignored by the first-order types. gainDb only by Bell / shelves / Tilt1.
    Note: bilinear designs cramp near Nyquist; the EQ project adds matched designs on top. */
inline BiquadCoeffs designBiquad (FilterType type, double sampleRate, double freq, double Q = 0.7071067811865476, double gainDb = 0.0) noexcept
{
    freq = std::clamp (freq, 1.0, sampleRate * 0.4999);
    Q = std::max (Q, 1.0e-4);
    const double w0 = twoPi * freq / sampleRate, c = std::cos (w0), s = std::sin (w0);
    const double alpha = s / (2.0 * Q);
    const double A = std::pow (10.0, gainDb / 40.0);
    double b0 = 1, b1 = 0, b2 = 0, a0 = 1, a1 = 0, a2 = 0;

    switch (type)
    {
        case FilterType::LowPass:  b0 = (1 - c) / 2; b1 = 1 - c; b2 = b0; a0 = 1 + alpha; a1 = -2 * c; a2 = 1 - alpha; break;
        case FilterType::HighPass: b0 = (1 + c) / 2; b1 = -(1 + c); b2 = b0; a0 = 1 + alpha; a1 = -2 * c; a2 = 1 - alpha; break;
        case FilterType::BandPass: b0 = alpha; b1 = 0; b2 = -alpha; a0 = 1 + alpha; a1 = -2 * c; a2 = 1 - alpha; break;
        case FilterType::Notch:    b0 = 1; b1 = -2 * c; b2 = 1; a0 = 1 + alpha; a1 = -2 * c; a2 = 1 - alpha; break;
        case FilterType::AllPass:  b0 = 1 - alpha; b1 = -2 * c; b2 = 1 + alpha; a0 = 1 + alpha; a1 = -2 * c; a2 = 1 - alpha; break;
        case FilterType::Bell:
            b0 = 1 + alpha * A; b1 = -2 * c; b2 = 1 - alpha * A; a0 = 1 + alpha / A; a1 = -2 * c; a2 = 1 - alpha / A; break;
        case FilterType::LowShelf:
        {
            const double r = 2 * std::sqrt (A) * alpha;
            b0 = A * ((A + 1) - (A - 1) * c + r); b1 = 2 * A * ((A - 1) - (A + 1) * c); b2 = A * ((A + 1) - (A - 1) * c - r);
            a0 = (A + 1) + (A - 1) * c + r; a1 = -2 * ((A - 1) + (A + 1) * c); a2 = (A + 1) + (A - 1) * c - r;
            break;
        }
        case FilterType::HighShelf:
        {
            const double r = 2 * std::sqrt (A) * alpha;
            b0 = A * ((A + 1) + (A - 1) * c + r); b1 = -2 * A * ((A - 1) + (A + 1) * c); b2 = A * ((A + 1) + (A - 1) * c - r);
            a0 = (A + 1) - (A - 1) * c + r; a1 = 2 * ((A - 1) - (A + 1) * c); a2 = (A + 1) - (A - 1) * c - r;
            break;
        }
        case FilterType::Tilt1:
        {
            // H(s) = sqrt(G) (s + w/sqrt(G)) / (s + w sqrt(G)), G = 10^(gainDb/20): -g/2 dB at DC, +g/2 dB at HF, 0 dB at freq.
            const double K = std::tan (pi * freq / sampleRate), sg = std::sqrt (std::pow (10.0, gainDb / 20.0));
            b0 = sg * (1 + K / sg); b1 = sg * (K / sg - 1); b2 = 0;
            a0 = 1 + K * sg; a1 = K * sg - 1; a2 = 0;
            break;
        }
        case FilterType::LowPass1:
        {
            const double K = std::tan (pi * freq / sampleRate);
            b0 = K; b1 = K; a0 = 1 + K; a1 = K - 1; break;
        }
        case FilterType::HighPass1:
        {
            const double K = std::tan (pi * freq / sampleRate);
            b0 = 1; b1 = -1; a0 = 1 + K; a1 = K - 1; break;
        }
    }
    return { b0 / a0, b1 / a0, b2 / a0, a1 / a0, a2 / a0 };
}

/** Transposed direct form II, double precision state (low noise at low frequencies, no denormal issue
    in practice because the state is double; ScopedNoDenormals covers the float path). */
class Biquad
{
public:
    void setCoeffs (const BiquadCoeffs& k) noexcept { c = k; }
    const BiquadCoeffs& coeffs() const noexcept { return c; }
    void reset() noexcept { z1 = z2 = 0.0; }

    double process (double x) noexcept
    {
        const double y = c.b0 * x + z1;
        z1 = c.b1 * x - c.a1 * y + z2;
        z2 = c.b2 * x - c.a2 * y;
        return y;
    }
    void process (float* x, int n) noexcept { for (int i = 0; i < n; ++i) x[i] = (float) process ((double) x[i]); }

private:
    BiquadCoeffs c;
    double z1 = 0.0, z2 = 0.0;
};

/** DC blocker (first-order high-pass, 0 dB passband), used after asymmetric nonlinearities. */
class DcBlocker
{
public:
    void prepare (double sampleRate, double cutoffHz = 5.0) noexcept { R = std::exp (-twoPi * cutoffHz / sampleRate); g = (1.0 + R) * 0.5; reset(); }
    void reset() noexcept { x1 = y1 = 0.0; }
    double process (double x) noexcept { const double y = g * (x - x1) + R * y1; x1 = x; y1 = y; return y; }
private:
    double R = 0.9995, g = 1.0, x1 = 0.0, y1 = 0.0;
};
} // namespace xaza::dsp
