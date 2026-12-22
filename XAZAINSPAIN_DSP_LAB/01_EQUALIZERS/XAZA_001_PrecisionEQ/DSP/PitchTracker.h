// XAZA PRECISION EQ - pitch tracker for harmonic tracking bands. JUCE-free, depends only on XazaDSP Core.
//
// Causal YIN (de Cheveigne & Kawahara, JASA 2002) on the mono sum, decimated to ~12 kHz after a 4th-order
// Butterworth anti-alias low pass. Range 40-1500 Hz. Every 64 decimated samples (~5.3 ms):
//   d(tau)  = sum_{j<W} (x_j - x_{j+tau})^2,  W = max lag
//   d'(tau) = d(tau) * tau / sum_{1..tau} d          (cumulative mean normalised difference)
//   tau*    = first local minimum with d' < 0.12, refined by parabolic interpolation of d; f0 = fsd / tau*
// Unvoiced (no dip below 0.12, or level < -70 dBFS): the last pitch is held. The output is the median of the
// last 3 estimates (rejects single-frame octave slips). No latency is added to the audio path; the estimate
// describes the last ~25 ms of input (window + hop).
#pragma once
#include <xazadsp/XazaDSP.h>
#include <algorithm>
#include <array>
#include <vector>

namespace xaza::eq
{
using namespace xaza::dsp;

class PitchTracker
{
public:
    static constexpr double minHz = 40.0, maxHz = 1500.0, threshold = 0.12;
    static constexpr int hop = 64;

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        decim = std::max (1, (int) std::lround (fs / 12000.0));
        fsd = fs / decim;
        const double fc = std::min (4000.0, 0.4 * fsd);
        aa[0].setCoeffs (designBiquad (FilterType::LowPass, fs, fc, 0.5411961001461970));
        aa[1].setCoeffs (designBiquad (FilterType::LowPass, fs, fc, 1.3065629648763766));
        maxTau = (int) std::ceil (fsd / minHz);
        minTau = std::max (2, (int) std::floor (fsd / maxHz));
        W = maxTau;
        len = W + maxTau + 2;
        buf.assign ((size_t) len, 0.0);
        frame.assign ((size_t) len, 0.0);
        d.assign ((size_t) maxTau + 2, 0.0);
        raw.assign ((size_t) maxTau + 2, 0.0);
        reset();
    }

    void reset()
    {
        for (auto& b : aa) b.reset();
        std::fill (buf.begin(), buf.end(), 0.0);
        pos = phase = count = 0;
        f0 = 0.0;
        history = { 0.0, 0.0, 0.0 };
        voiced = false;
    }

    /** Feed one block (mono sum is formed here). */
    void process (const float* const* ch, int channels, int n) noexcept
    {
        for (int i = 0; i < n; ++i)
        {
            double x = ch[0][i];
            if (channels > 1) x = 0.5 * (x + ch[1][i]);
            x = aa[1].process (aa[0].process (x));
            if (++phase < decim) continue;
            phase = 0;
            buf[(size_t) pos] = x;
            pos = (pos + 1) % len;
            if (++count >= hop) { count = 0; analyse(); }
        }
    }

    /** Current pitch in Hz (held through unvoiced parts); 0 before the first voiced frame. */
    double pitchHz() const noexcept { return f0; }
    bool isVoiced() const noexcept { return voiced; }

private:
    void analyse() noexcept
    {
        double energy = 0.0;
        for (int k = 0; k < len; ++k)
        {
            const double v = buf[(size_t) ((pos + k) % len)];   // oldest first
            frame[(size_t) k] = v;
            energy += v * v;
        }
        voiced = false;
        if (energy / len < 1.0e-7) return;   // < -70 dBFS: hold

        const double* x = frame.data();
        d[0] = 1.0;
        double running = 0.0;
        int found = -1;
        for (int tau = 1; tau <= maxTau; ++tau)
        {
            double s = 0.0;
            for (int j = 0; j < W; ++j) { const double e = x[j] - x[j + tau]; s += e * e; }
            running += s;
            raw[(size_t) tau] = s;
            d[(size_t) tau] = running > 0.0 ? s * tau / running : 1.0;
        }
        for (int tau = minTau; tau < maxTau; ++tau)
            if (d[(size_t) tau] < threshold)
            {
                while (tau + 1 < maxTau && d[(size_t) tau + 1] < d[(size_t) tau]) ++tau;
                found = tau;
                break;
            }
        if (found < 0) return;

        double t = found;
        // refine on the raw difference function (its minimum is closer to parabolic than the normalised one)
        const double a = raw[(size_t) found - 1], b = raw[(size_t) found], c = raw[(size_t) found + 1];
        const double den = a - 2.0 * b + c;
        if (den > 0.0) t += 0.5 * (a - c) / den;
        const double est = fsd / t;
        if (est < minHz || est > maxHz) return;

        voiced = true;
        history = { history[1], history[2], est };
        if (f0 <= 0.0) history = { est, est, est };
        auto h = history;
        std::sort (h.begin(), h.end());
        f0 = h[1];
    }

    double fs = 48000.0, fsd = 12000.0, f0 = 0.0;
    int decim = 4, maxTau = 300, minTau = 8, W = 300, len = 602, pos = 0, phase = 0, count = 0;
    bool voiced = false;
    std::array<Biquad, 2> aa {};
    std::vector<double> buf, frame, d, raw;
    std::array<double, 3> history {};
};
} // namespace xaza::eq
