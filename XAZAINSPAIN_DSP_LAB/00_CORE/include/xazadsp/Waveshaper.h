// XazaDSP Core - static nonlinear curves with closed-form antiderivatives, and first-order ADAA.
#pragma once
#include "Common.h"
#include <array>

namespace xaza::dsp
{
/** Normalised odd curves: unity slope at 0, output limited to |y| <= 1 (except Linear).
    Each has f(x) and its antiderivative F(x) with F(0) = 0 (needed by ADAA). */
enum class Curve { Hard, Knee, Cubic, Tanh, Sigmoid, Linear };

inline double logCosh (double u) noexcept
{
    const double a = std::abs (u);
    return a + std::log1p (std::exp (-2.0 * a)) - 0.6931471805599453;
}

struct Shaper
{
    Curve curve = Curve::Hard;
    double knee = 0.2;   // Knee curve: half-width of the quadratic knee around 1 (0.001 .. 0.999)

    double f (double x) const noexcept
    {
        const double a = std::abs (x), s = x < 0.0 ? -1.0 : 1.0;
        switch (curve)
        {
            case Curve::Hard:    return std::clamp (x, -1.0, 1.0);
            case Curve::Knee:
            {
                const double c = 1.0 - knee;
                if (a <= c) return x;
                if (a >= 1.0 + knee) return s;
                const double d = a - c;
                return s * (a - d * d / (4.0 * knee));
            }
            case Curve::Cubic:   return a >= 1.5 ? s : x - (4.0 / 27.0) * x * x * x;
            case Curve::Tanh:    return std::tanh (x);
            case Curve::Sigmoid: return x / std::sqrt (1.0 + x * x);
            case Curve::Linear:  return x;
        }
        return x;
    }

    double F (double x) const noexcept
    {
        const double a = std::abs (x);
        switch (curve)
        {
            case Curve::Hard:    return a <= 1.0 ? 0.5 * x * x : a - 0.5;
            case Curve::Knee:
            {
                const double c = 1.0 - knee, e = 1.0 + knee;
                if (a <= c) return 0.5 * a * a;
                if (a < e) { const double d = a - c; return 0.5 * a * a - d * d * d / (12.0 * knee); }
                return 0.5 * e * e - (2.0 / 3.0) * knee * knee + (a - e);
            }
            case Curve::Cubic:   return a >= 1.5 ? a - 0.5625 : 0.5 * x * x - x * x * x * x / 27.0;
            case Curve::Tanh:    return logCosh (x);
            case Curve::Sigmoid: return std::sqrt (1.0 + x * x) - 1.0;
            case Curve::Linear:  return 0.5 * x * x;
        }
        return 0.5 * x * x;
    }

    static const char* name (Curve c) noexcept
    {
        switch (c)
        {
            case Curve::Hard: return "Hard"; case Curve::Knee: return "Knee"; case Curve::Cubic: return "Cubic";
            case Curve::Tanh: return "Tanh"; case Curve::Sigmoid: return "Sigmoid"; case Curve::Linear: return "Linear";
        }
        return "?";
    }
};

/** First-order antiderivative anti-aliasing (Parker, Zavalishin, Le Bihan, DAFx-16):
        y[n] = (F(x[n]) - F(x[n-1])) / (x[n] - x[n-1])
    Its linear part is a half-sample average (response cos(w/2)); a short symmetric FIR equaliser,
    fitted minimax with unity DC gain, cancels that droop up to 20 kHz:
        oversampling >= 4x : 3 taps, residual <= 0.01 dB, total delay 1.5 samples
        oversampling <= 2x : 7 taps, residual <= 0.003 dB (up to 20 kHz at 2x 44.1 kHz), total delay 3.5 samples
    Pass latency() as Oversampler downShift so the plugin latency stays an integer.
    At 1x no short equaliser can restore the top octave (see ALGORITHM.md): use ADAA oversampled. */
class Adaa1
{
public:
    void prepare (int channels, int oversampling = 4)
    {
        st.assign ((size_t) std::max (1, channels), {});
        if (oversampling >= 4) { len = 3; eq = { -0.13565398, 1.27130795, -0.13565398, 0, 0, 0, 0 }; }
        else { len = 7; eq = { -0.01203664, 0.08677877, -0.36665445, 1.58382463, -0.36665445, 0.08677877, -0.01203664 }; }
    }
    void reset() { for (auto& s : st) s = {}; }
    double latency() const noexcept { return 0.5 + (len - 1) / 2; }

    template <typename Fn, typename AntiFn>
    double process (int ch, double x, Fn&& f, AntiFn&& F) noexcept
    {
        auto& s = st[(size_t) ch];
        const double dx = x - s.x1;
        const double Fx = F (x);
        // ill-conditioned difference quotient -> evaluate f at the midpoint (first-order accurate)
        const double y = std::abs (dx) > 1.0e-5 ? (Fx - s.F1) / dx : f (0.5 * (x + s.x1));
        s.x1 = x; s.F1 = Fx; s.p1 = f (x);
        return correct (s, y);
    }

    /** Same latency / linear response for an already shaped sample (bypassed ADAA). */
    double processPlain (int ch, double fx, double x) noexcept
    {
        auto& s = st[(size_t) ch];
        const double y = 0.5 * (fx + s.p1);
        s.p1 = fx; s.x1 = x; s.F1 = 0.0;
        return correct (s, y);
    }

    /** Keeps the cached F(x[n-1]) consistent after the curve parameters changed. */
    template <typename AntiFn>
    void refresh (int ch, AntiFn&& F) noexcept { auto& s = st[(size_t) ch]; s.F1 = F (s.x1); }

private:
    struct State { double x1 = 0, F1 = 0, p1 = 0; double h[8] {}; int pos = 0; };
    double correct (State& s, double y) const noexcept
    {
        s.h[s.pos] = y;
        double out = 0.0;
        for (int k = 0; k < len; ++k) out += eq[(size_t) k] * s.h[(s.pos - k + 8) & 7];
        s.pos = (s.pos + 1) & 7;
        return out;
    }
    std::vector<State> st;
    std::array<double, 7> eq {};
    int len = 3;
};
} // namespace xaza::dsp
