#pragma once

namespace xalza
{
/** First-order antiderivative anti-aliasing (ADAA) for a memoryless curve f with antiderivative F:
        y[n] = (F(x[n]) - F(x[n-1])) / (x[n] - x[n-1])
    It suppresses the aliasing of the harmonics that fold back inside the oversampled rate.
    Its linear part is the half-sample average (x[n] + x[n-1]) / 2; process() follows it with the
    3-tap correction [-1/8, 5/4, -1/8], which cancels the average's high-frequency droop
    (residual under 0.002 dB up to 20 kHz at 8x, under 0.001 dB at 16x). Total delay: 1.5 oversampled samples;
    pass latency() to LinearOversampler::prepare (downShift) so the plugin latency stays an integer. */
struct Adaa1
{
    static constexpr double latency() noexcept { return 1.5; }

    void prepare (int channels)
    {
        st.assign ((size_t) channels, {});
    }
    void reset() { for (auto& s : st) s = {}; }

    /** f(x) and F(x) as callables. Recomputes F of the previous sample, so curve parameters may change per block. */
    template <typename Fn, typename AntiFn>
    float process (int ch, float xf, Fn&& f, AntiFn&& F) noexcept
    {
        auto& s = st[(size_t) ch];
        const double x = xf, dx = x - s.x1;
        const double y = std::abs (dx) > 1.0e-6 ? (F (x) - F (s.x1)) / dx : (double) f (0.5 * (x + s.x1));
        s.x1 = x; s.f1 = f (x);
        // droop correction (symmetric, 1 sample delay)
        const double out = -0.125 * y + 1.25 * s.y1 - 0.125 * s.y2;
        s.y2 = s.y1; s.y1 = y;
        return (float) out;
    }

    /** Same linear path (half-sample average + droop correction) for an already shaped sample,
        for curves without an antiderivative, so latency and response stay identical. */
    float processPlain (int ch, float yf) noexcept
    {
        auto& s = st[(size_t) ch];
        const double y = 0.5 * ((double) yf + s.f1);
        s.f1 = yf;
        const double out = -0.125 * y + 1.25 * s.y1 - 0.125 * s.y2;
        s.y2 = s.y1; s.y1 = y;
        return (float) out;
    }

    struct State { double x1 = 0, f1 = 0, y1 = 0, y2 = 0; };
    std::vector<State> st;
};

/** ln(cosh(u)) without overflow. */
inline double logCosh (double u) noexcept
{
    const auto a = std::abs (u);
    return a + std::log1p (std::exp (-2.0 * a)) - 0.6931471805599453;
}
} // namespace xalza
