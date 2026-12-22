// Polyphase IIR half-band filters (two parallel chains of first-order all-pass sections), minimum-phase,
// for 2x up / down sampling with no reported latency. Coefficients come from the closed-form elliptic
// half-band design (Valenzuela & Constantinides, "Digital signal processing schemes for efficient
// interpolation and decimation", IEE Proc. 1983): n coefficients and transition width tbw (fraction of the
// high rate, passband edge 0.25 - tbw). Own implementation.
#pragma once
#include <array>
#include <cmath>
#include <vector>

namespace xaza::zcl
{
inline std::vector<double> halfbandCoefs (int n, double tbw)
{
    const double pi = 3.14159265358979323846;
    double k = std::tan ((1.0 - 2.0 * tbw) * pi / 4.0); k *= k;
    const double kk = std::pow (1.0 - k * k, 0.25), e = 0.5 * (1.0 - kk) / (1.0 + kk), e4 = e * e * e * e;
    const double q = e * (1.0 + e4 * (2.0 + e4 * (15.0 + 150.0 * e4)));
    const int order = 2 * n + 1;
    std::vector<double> c ((size_t) n);
    for (int idx = 0; idx < n; ++idx)
    {
        const double m = idx + 1;
        double num = 0.0, den = 0.0, sgn = 1.0;
        for (int i = 0; i < 60; ++i, sgn = -sgn)
        {
            const double t = std::pow (q, (double) (i * (i + 1))) * std::sin ((2 * i + 1) * m * pi / order) * sgn;
            num += t; if (std::abs (t) < 1.0e-100) break;
        }
        sgn = -1.0;
        for (int i = 1; i < 60; ++i, sgn = -sgn)
        {
            const double t = std::pow (q, (double) (i * i)) * std::cos (2 * i * m * pi / order) * sgn;
            den += t; if (std::abs (t) < 1.0e-100) break;
        }
        num *= std::pow (q, 0.25); den += 0.5;
        const double w2 = (num / den) * (num / den);
        const double x = std::sqrt ((1.0 - w2 * k) * (1.0 - w2 / k)) / (1.0 + w2);
        c[(size_t) idx] = (1.0 - x) / (1.0 + x);
    }
    return c;
}

/** One 2x stage for one channel. Even-indexed coefficients form chain 0, odd-indexed chain 1. */
class HalfbandStage
{
public:
    void prepare (const std::vector<double>& coefs) { c = coefs; su.assign (c.size(), {}); sd.assign (c.size(), {}); }
    void reset() { for (auto& s : su) s = {}; for (auto& s : sd) s = {}; }

    /** One base-rate sample in, two high-rate samples out. */
    void up (double x, double& y0, double& y1) noexcept { y0 = chain (su, 0, x); y1 = chain (su, 1, x); }
    /** Two high-rate samples in, one base-rate sample out. */
    double down (double x0, double x1) noexcept { return 0.5 * (chain (sd, 0, x1) + chain (sd, 1, x0)); }

private:
    struct S { double x1 = 0.0, y1 = 0.0; };
    double chain (std::vector<S>& st, int path, double x) noexcept
    {
        for (size_t i = (size_t) path; i < c.size(); i += 2)
        {
            auto& s = st[i];
            const double y = c[i] * (x - s.y1) + s.x1;
            s.x1 = x; s.y1 = y; x = y;
        }
        return x;
    }
    std::vector<double> c;
    std::vector<S> su, sd;
};
} // namespace xaza::zcl
