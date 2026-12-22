// XazaDSP Core - XAZAINSPAIN AUDIO TECHNOLOGIES
// Common constants and helpers. Header-only, C++20, no framework dependency.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <vector>

#if defined(__SSE__) || defined(_M_X64) || defined(_M_AMD64) || (defined(_M_IX86_FP) && _M_IX86_FP >= 1)
  #include <xmmintrin.h>
  #define XAZADSP_HAS_SSE 1
#endif

namespace xaza::dsp
{
inline constexpr double pi = std::numbers::pi;
inline constexpr double twoPi = 2.0 * std::numbers::pi;

inline double dbToGain (double db) noexcept { return std::pow (10.0, db / 20.0); }
inline double gainToDb (double g, double floorDb = -240.0) noexcept
{
    return g > 0.0 ? std::max (floorDb, 20.0 * std::log10 (g)) : floorDb;
}
inline double powerToDb (double p, double floorDb = -240.0) noexcept
{
    return p > 0.0 ? std::max (floorDb, 10.0 * std::log10 (p)) : floorDb;
}

/** One-pole coefficient for a time constant in seconds (63 % step response). */
inline double timeConstantCoeff (double seconds, double sampleRate) noexcept
{
    return seconds <= 0.0 ? 0.0 : std::exp (-1.0 / (seconds * sampleRate));
}

/** Replaces NaN / Inf by 0 (audio-thread input sanitising). Returns true when something was replaced. */
inline bool sanitize (float* x, int n) noexcept
{
    bool bad = false;
    for (int i = 0; i < n; ++i)
        if (! std::isfinite (x[i])) { x[i] = 0.0f; bad = true; }
    return bad;
}

inline bool allFinite (const float* x, int n) noexcept
{
    for (int i = 0; i < n; ++i)
        if (! std::isfinite (x[i])) return false;
    return true;
}

/** Flush-to-zero + denormals-are-zero for the scope (x86 SSE). On other CPUs it is a no-op;
    every recursive filter in the library also keeps its state out of the denormal range by design
    (double precision state; see KNOWN_ISSUES for ARM). */
class ScopedNoDenormals
{
public:
#if XAZADSP_HAS_SSE
    ScopedNoDenormals() noexcept : old (_mm_getcsr()) { _mm_setcsr (old | 0x8040u); }
    ~ScopedNoDenormals() noexcept { _mm_setcsr (old); }
private:
    unsigned int old;
#else
    ScopedNoDenormals() noexcept = default;
#endif
};

/** Dot product with 8 independent partial sums: lets the compiler use SIMD lanes (SSE/AVX/NEON)
    without -ffast-math, and keeps the summation order fixed (bit-identical on every block size). */
inline float dot (const float* a, const float* b, int n) noexcept
{
    float s[8] {};
    int i = 0;
    for (; i + 8 <= n; i += 8)
        for (int k = 0; k < 8; ++k) s[k] += a[i + k] * b[i + k];
    float r = ((s[0] + s[4]) + (s[1] + s[5])) + ((s[2] + s[6]) + (s[3] + s[7]));
    for (; i < n; ++i) r += a[i] * b[i];
    return r;
}

/** Exact comparison without -Wfloat-equal (for change detection, not for tolerances). */
inline bool exactlyEqual (double a, double b) noexcept { return ! (a < b || a > b); }
inline bool isPowerOfTwo (int n) noexcept { return n > 0 && (n & (n - 1)) == 0; }
inline int nextPowerOfTwo (int n) noexcept { int p = 1; while (p < n) p <<= 1; return p; }

/** Zeroth-order modified Bessel function of the first kind (Kaiser window). */
inline double besselI0 (double x) noexcept
{
    double sum = 1.0, term = 1.0;
    for (int k = 1; k < 64; ++k)
    {
        term *= (x * 0.5 / k) * (x * 0.5 / k);
        sum += term;
        if (term < sum * 1.0e-17) break;
    }
    return sum;
}
} // namespace xaza::dsp
