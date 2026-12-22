// XazaDSP Core - magnitude-matched digital filters from analog prototypes (no bilinear cramping).
//
// Method (public literature: M. Vicanek, "Matched Second Order Digital Filters", 2016):
//   poles  = impulse-invariant images of the analog poles  (z = exp(s * w0))
//   zeros  = fitted so that |H(e^jw)|^2 equals the analog |H(jW)|^2 at DC, at Nyquist and at one
//            matching frequency (the corner/centre), then factored as a minimum-phase numerator.
// It is applied here to any 2nd-order prototype (bell, shelves, low/high/band pass) and to
// 1st-order prototypes (matched at DC and Nyquist). If a design is ill-conditioned the caller
// gets `false` and should fall back to the bilinear design (designBiquad), which is what the
// EQ engine does.
#pragma once
#include "Biquad.h"
#include <complex>

namespace xaza::dsp::analog
{
/** H(s) = (n2 s^2 + n1 s + n0) / (d2 s^2 + d1 s + d0), s normalised to the corner frequency.
    For a first-order prototype n2 = d2 = 0. */
struct Prototype
{
    double n2 = 0, n1 = 0, n0 = 1, d2 = 0, d1 = 0, d0 = 1;

    bool firstOrder() const noexcept { return exactlyEqual (d2, 0.0); }

    /** |H(jW)|^2, W = f / fc. */
    double magnitude2 (double W) const noexcept
    {
        const double nr = n0 - n2 * W * W, ni = n1 * W, dr = d0 - d2 * W * W, di = d1 * W;
        return (nr * nr + ni * ni) / std::max (1.0e-300, dr * dr + di * di);
    }
    double magnitudeDb (double W) const noexcept { return powerToDb (magnitude2 (W)); }
};

inline Prototype bell (double gainDb, double Q) noexcept
{
    const double A = std::pow (10.0, gainDb / 40.0);
    return { 1.0, A / Q, 1.0, 1.0, 1.0 / (A * Q), 1.0 };
}
inline Prototype lowShelf (double gainDb, double Q) noexcept    // DC gain = gainDb, HF = 0 dB
{
    const double A = std::pow (10.0, gainDb / 40.0), r = std::sqrt (A) / Q;
    return { A, A * r, A * A, A, r, 1.0 };
}
inline Prototype highShelf (double gainDb, double Q) noexcept   // DC = 0 dB, HF gain = gainDb
{
    const double A = std::pow (10.0, gainDb / 40.0), r = std::sqrt (A) / Q;
    return { A * A, A * r, A, 1.0, r, A };
}
inline Prototype lowPass2 (double Q) noexcept  { return { 0.0, 0.0, 1.0, 1.0, 1.0 / Q, 1.0 }; }
inline Prototype highPass2 (double Q) noexcept { return { 1.0, 0.0, 0.0, 1.0, 1.0 / Q, 1.0 }; }
inline Prototype bandPass2 (double Q) noexcept { return { 0.0, 1.0 / Q, 0.0, 1.0, 1.0 / Q, 1.0 }; }
inline Prototype lowPass1() noexcept           { return { 0.0, 0.0, 1.0, 0.0, 1.0, 1.0 }; }
inline Prototype highPass1() noexcept          { return { 0.0, 1.0, 0.0, 0.0, 1.0, 1.0 }; }
/** First-order tilt: -g/2 dB at DC, +g/2 dB at HF, 0 dB at fc. */
inline Prototype tilt1 (double gainDb) noexcept
{
    const double sg = std::sqrt (std::pow (10.0, gainDb / 20.0));
    return { 0.0, sg, 1.0, 0.0, 1.0, sg };
}
} // namespace xaza::dsp::analog

namespace xaza::dsp
{
/** Magnitude-matched design of an analog prototype with corner fc at sample rate fs.
    Returns false (and leaves `out` untouched) when the fit is ill-conditioned. */
inline bool designMatched (const analog::Prototype& p, double fs, double fc, BiquadCoeffs& out) noexcept
{
    const double w0 = twoPi * fc / fs;
    if (! (w0 > 0.0) || ! std::isfinite (w0)) return false;
    const double nyqW = pi / w0;   // Nyquist expressed in units of fc

    if (p.firstOrder())
    {
        if (exactlyEqual (p.d1, 0.0)) return false;
        const double pole = std::exp (-p.d0 / p.d1 * w0);
        const double g0 = std::sqrt (p.magnitude2 (0.0)), gN = std::sqrt (p.magnitude2 (nyqW));
        const double b0 = 0.5 * (g0 * (1.0 - pole) + gN * (1.0 + pole));
        const double b1 = 0.5 * (g0 * (1.0 - pole) - gN * (1.0 + pole));
        if (! std::isfinite (b0) || ! std::isfinite (b1)) return false;
        out = { b0, b1, 0.0, -pole, 0.0 };
        return true;
    }

    // impulse-invariant poles
    const std::complex<double> disc = std::sqrt (std::complex<double> (p.d1 * p.d1 - 4.0 * p.d2 * p.d0, 0.0));
    const std::complex<double> s1 = (-p.d1 + disc) / (2.0 * p.d2), s2 = (-p.d1 - disc) / (2.0 * p.d2);
    const std::complex<double> z1 = std::exp (s1 * w0), z2 = std::exp (s2 * w0);
    const double a1 = -(z1 + z2).real(), a2 = (z1 * z2).real();

    // |A(e^jw)|^2 = A0 phi0 + A1 phi1 + A2 phi2,  phi0 = cos^2(w/2), phi1 = sin^2(w/2), phi2 = 4 phi0 phi1
    const double A0 = (1.0 + a1 + a2) * (1.0 + a1 + a2), A1 = (1.0 - a1 + a2) * (1.0 - a1 + a2), A2 = -4.0 * a2;
    const double wm = std::min (w0, 0.8 * pi);          // matching frequency (corner, kept away from Nyquist)
    const double ph1 = std::sin (0.5 * wm) * std::sin (0.5 * wm), ph0 = 1.0 - ph1, ph2 = 4.0 * ph0 * ph1;
    const double B0 = A0 * p.magnitude2 (0.0);
    const double B1 = A1 * p.magnitude2 (nyqW);
    const double B2 = (p.magnitude2 (wm / w0) * (A0 * ph0 + A1 * ph1 + A2 * ph2) - B0 * ph0 - B1 * ph1) / ph2;

    if (exactlyEqual (p.n0, 0.0) && exactlyEqual (p.n1, 0.0))
    {
        // pure s^2 numerator (high-pass): keep the double zero at DC, match the gain at wm
        const double k = std::sqrt (p.magnitude2 (wm / w0) * (A0 * ph0 + A1 * ph1 + A2 * ph2)) / (4.0 * ph1);
        if (! std::isfinite (k)) return false;
        out = { k, -2.0 * k, k, a1, a2 };
        return out.isStable();
    }

    const double W0 = std::sqrt (B0), W1 = std::sqrt (B1), S = 0.5 * (W0 + W1), D = S * S + B2;
    if (! (D >= 0.0) || ! std::isfinite (B2) || ! std::isfinite (D)) return false;
    const double b0 = 0.5 * (S + std::sqrt (D)), b1 = 0.5 * (W0 - W1), b2 = S - b0;
    if (! (b0 > 1.0e-300) || ! std::isfinite (b0)) return false;
    out = { b0, b1, b2, a1, a2 };
    return out.isStable();
}
} // namespace xaza::dsp
