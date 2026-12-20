// XazaDSP Core - radix-2 FFT and analysis windows.
#pragma once
#include "Common.h"
#include <complex>

namespace xaza::dsp
{
/** In-place iterative radix-2 complex FFT, double precision. Tables are built in prepare();
    forward()/inverse() never allocate. inverse() scales by 1/N so inverse(forward(x)) == x. */
class Fft
{
public:
    using Complex = std::complex<double>;

    explicit Fft (int size = 0) { if (size > 0) prepare (size); }

    void prepare (int size)
    {
        n = isPowerOfTwo (size) ? size : nextPowerOfTwo (size);
        bits = 0; while ((1 << bits) < n) ++bits;
        rev.resize ((size_t) n);
        for (int i = 0; i < n; ++i)
        {
            int r = 0;
            for (int b = 0; b < bits; ++b) if (i & (1 << b)) r |= 1 << (bits - 1 - b);
            rev[(size_t) i] = r;
        }
        tw.resize ((size_t) std::max (1, n / 2));
        for (int k = 0; k < n / 2; ++k) tw[(size_t) k] = std::polar (1.0, -twoPi * k / n);
        scratch.assign ((size_t) n, {});
    }

    int size() const noexcept { return n; }

    void forward (Complex* x) const noexcept { transform (x, false); }
    void inverse (Complex* x) const noexcept
    {
        transform (x, true);
        const double s = 1.0 / n;
        for (int i = 0; i < n; ++i) x[i] *= s;
    }

    /** Real input of length N -> N/2+1 bins. Uses an internal scratch buffer (not thread-safe per instance). */
    void forwardReal (const double* in, Complex* out) noexcept
    {
        for (int i = 0; i < n; ++i) scratch[(size_t) i] = { in[i], 0.0 };
        forward (scratch.data());
        for (int k = 0; k <= n / 2; ++k) out[k] = scratch[(size_t) k];
    }
    /** N/2+1 bins (Hermitian) -> real output of length N. */
    void inverseReal (const Complex* in, double* out) noexcept
    {
        for (int k = 0; k <= n / 2; ++k) scratch[(size_t) k] = in[k];
        for (int k = n / 2 + 1; k < n; ++k) scratch[(size_t) k] = std::conj (in[n - k]);
        inverse (scratch.data());
        for (int i = 0; i < n; ++i) out[i] = scratch[(size_t) i].real();
    }

private:
    void transform (Complex* x, bool inv) const noexcept
    {
        for (int i = 0; i < n; ++i)
        {
            const int r = rev[(size_t) i];
            if (r > i) std::swap (x[i], x[r]);
        }
        for (int len = 2; len <= n; len <<= 1)
        {
            const int half = len >> 1, step = n / len;
            for (int i = 0; i < n; i += len)
                for (int j = 0; j < half; ++j)
                {
                    const Complex w = inv ? std::conj (tw[(size_t) (j * step)]) : tw[(size_t) (j * step)];
                    const Complex u = x[i + j], v = x[i + j + half] * w;
                    x[i + j] = u + v;
                    x[i + j + half] = u - v;
                }
        }
    }

    int n = 0, bits = 0;
    std::vector<int> rev;
    std::vector<Complex> tw, scratch;
};

namespace window
{
    /** periodic = true for spectral analysis / OLA, false for symmetric FIR design. */
    inline std::vector<double> hann (int n, bool periodic = true)
    {
        std::vector<double> w ((size_t) n);
        const double d = periodic ? n : n - 1;
        for (int i = 0; i < n; ++i) w[(size_t) i] = 0.5 - 0.5 * std::cos (twoPi * i / d);
        return w;
    }
    inline std::vector<double> blackmanHarris (int n, bool periodic = true)
    {
        std::vector<double> w ((size_t) n);
        const double d = periodic ? n : n - 1;
        for (int i = 0; i < n; ++i)
        {
            const double x = twoPi * i / d;
            w[(size_t) i] = 0.35875 - 0.48829 * std::cos (x) + 0.14128 * std::cos (2 * x) - 0.01168 * std::cos (3 * x);
        }
        return w;
    }
    inline std::vector<double> kaiser (int n, double beta)
    {
        std::vector<double> w ((size_t) n);
        const double i0b = besselI0 (beta);
        for (int i = 0; i < n; ++i)
        {
            const double r = n > 1 ? 2.0 * i / (n - 1) - 1.0 : 0.0;
            w[(size_t) i] = besselI0 (beta * std::sqrt (std::max (0.0, 1.0 - r * r))) / i0b;
        }
        return w;
    }
    /** Kaiser beta for a stopband attenuation in dB (Kaiser 1974). */
    inline double kaiserBeta (double attenuationDb)
    {
        if (attenuationDb > 50.0) return 0.1102 * (attenuationDb - 8.7);
        if (attenuationDb >= 21.0) return 0.5842 * std::pow (attenuationDb - 21.0, 0.4) + 0.07886 * (attenuationDb - 21.0);
        return 0.0;
    }
} // namespace window
} // namespace xaza::dsp
