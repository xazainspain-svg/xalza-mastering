// XAZA BUCKET DELAY - engine (catalogue 073). Analog-style ("bucket-brigade") modulated delay, original design:
//  - the bandwidth follows the delay time like a clocked analog delay line: a line of N stages delays by T = N / (2 f_clk),
//    so its Nyquist frequency is f_clk / 2 = N / (4 T). Each pass has a 4th-order Butterworth anti-alias filter (write)
//    and a 4th-order Butterworth reconstruction filter (read) at f_c = 0.8 * N / (4 T) = 0.2 N / T (capped at 0.45 fs).
//    Stages: Short 2048, Medium 4096, Long 8192 (longer line = more bandwidth at the same time). Own model.
//  - modes Single, Dual (independent L/R times), Ping-Pong; feedback 0..120 % (above 100 % it is held by the drive curve);
//  - drive: 0 = linear up to |x| = 2 (soft ceiling 4); above, tanh with first-order antiderivative anti-aliasing, scaled back so small signals keep level;
//  - modulation: sine LFO 0.1..10 Hz with depth given as peak pitch deviation in cents (L sine, R cosine);
//  - time changes glide (one-pole 120 ms) and the bandwidth follows the gliding time. Low cut (2nd order) in the loop.
// No code, tunings, curves or presets of any product are used.
#pragma once
#include <xazadsp/XazaDSP.h>
#include <algorithm>
#include <cmath>
#include <vector>

namespace xaza::bbd
{
enum class Mode { Single = 0, Dual, PingPong };
enum class Stages { Short = 0, Medium, Long };

struct Settings
{
    Mode mode = Mode::Single;
    Stages stages = Stages::Medium;
    float timeMsL = 300.0f, timeMsR = 300.0f;   // 10..2000 (R used in Dual only)
    float feedback = 0.4f;     // 0..1.2
    float lowCut = 80.0f;      // 20..1000 Hz, <= 20.5 = off
    float drive = 0.3f;        // 0..1 -> 0..18 dB into the curve; 0 = linear (no curve)
    float modRate = 0.6f;      // 0.1..10 Hz
    float modCents = 6.0f;     // 0..50 cents peak pitch deviation
    float width = 1.0f;        // 0..1.5
    float mix = 0.3f;          // 0..1
};

namespace detail
{
constexpr double kMaxDelaySec = 2.0, kGlideSec = 0.12;
constexpr double kStages[3] = { 2048.0, 4096.0, 8192.0 };
constexpr double kQ1 = 0.5411961001461970, kQ2 = 1.3065629648763766;   // 4th-order Butterworth sections

inline double logcosh (double x) { const double a = std::abs (x); return a + std::log1p (std::exp (-2.0 * a)) - 0.6931471805599453; }

struct Line
{
    std::vector<float> buf; int mask = 0, w = 0;
    void prepare (int maxLen) { int n = 1; while (n < maxLen + 8) n <<= 1; buf.assign ((size_t) n, 0.0f); mask = n - 1; w = 0; }
    void clear() { std::fill (buf.begin(), buf.end(), 0.0f); w = 0; }
    void push (float v) { buf[(size_t) w] = v; w = (w + 1) & mask; }
    float tap (int d) const { return buf[(size_t) ((w - 1 - d) & mask)]; }
    /** read d samples back (d >= 1; d = 1 is the sample pushed last), cubic Hermite */
    float read (double d) const
    {
        d -= 1.0;
        const int i = (int) std::floor (d); const float f = (float) (d - i);
        const float xm1 = tap (i - 1), x0 = tap (i), x1 = tap (i + 1), x2 = tap (i + 2);
        const float c1 = 0.5f * (x1 - xm1), c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2, c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
        return ((c3 * f + c2) * f + c1) * f + x0;
    }
};
}

class BucketEngine
{
public:
    /** Cut-off (Hz) of the anti-alias and reconstruction filters for a delay of `ms` with the given line length. */
    static double bandwidthHz (Stages st, double ms, double fs)
    {
        return std::min (0.2 * detail::kStages[(int) st] / (std::max (ms, 1.0) * 0.001), 0.45 * fs);
    }

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        for (auto& l : line) l.prepare ((int) std::ceil ((detail::kMaxDelaySec + 0.05) * fs) + 8);
        glideA = std::exp (-1.0 / (detail::kGlideSec * fs));
        configured = false;
        reset();
    }

    void reset()
    {
        for (auto& l : line) l.clear();
        for (int c = 0; c < 2; ++c) { lc[c].reset(); for (auto& b : aa[c]) b.reset(); for (auto& b : rc[c]) b.reset(); x1[c] = 0; F1[c] = 0; }
        ph = 0; counter = 0;
        delayCur[0] = target (0); delayCur[1] = target (1);
        bwSet[0] = bwSet[1] = -1.0;
        updateBandwidth (true);
    }

    void setSettings (const Settings& ns)
    {
        const bool lcChanged = ! configured || ns.lowCut != s.lowCut;
        const bool stChanged = configured && ns.stages != s.stages;
        s = ns;
        if (lcChanged)
            for (int c = 0; c < 2; ++c)
                lc[c].setCoeffs (s.lowCut > 20.5f ? dsp::designBiquad (dsp::FilterType::HighPass, fs, s.lowCut) : dsp::BiquadCoeffs {});
        if (! configured) { delayCur[0] = target (0); delayCur[1] = target (1); configured = true; updateBandwidth (true); }
        else if (stChanged) updateBandwidth (true);
    }

    /** Delay time per channel in samples that the controls ask for (Ping-Pong and Single use the L time). */
    double target (int ch) const
    {
        const double ms = (s.mode == Mode::Dual && ch == 1) ? s.timeMsR : s.timeMsL;
        return std::clamp (ms, 10.0, detail::kMaxDelaySec * 1000.0) * 0.001 * fs;
    }

    /** Peak delay modulation (samples): pitch deviation p at rate f needs an amplitude p / (2 pi f). */
    double modDepth() const
    {
        const double p = std::pow (2.0, std::clamp (s.modCents, 0.0f, 50.0f) / 1200.0) - 1.0;
        return p / (dsp::twoPi * std::clamp (s.modRate, 0.1f, 10.0f)) * fs;
    }

    /** Magnitude (dB) of one pass through the loop (anti-alias + reconstruction + low cut) at hz, for the L time. */
    static double passDb (const Settings& s, double hz, double fs)
    {
        const double fc = bandwidthHz (s.stages, std::clamp ((double) s.timeMsL, 10.0, detail::kMaxDelaySec * 1000.0), fs);
        double db = 2.0 * (dsp::designBiquad (dsp::FilterType::LowPass, fs, fc, detail::kQ1).magnitudeDb (hz, fs)
                         + dsp::designBiquad (dsp::FilterType::LowPass, fs, fc, detail::kQ2).magnitudeDb (hz, fs));
        if (s.lowCut > 20.5f) db += dsp::designBiquad (dsp::FilterType::HighPass, fs, s.lowCut).magnitudeDb (hz, fs);
        if (s.drive > 0.0f)
        {
            // first-order ADAA averages two samples (|cos(w/2)|) and the half-sample read is a Hermite tap at 0.5
            const double w = dsp::twoPi * hz / fs;
            db += dsp::gainToDb (std::abs (std::cos (0.5 * w)));
            db += dsp::gainToDb (std::abs (2.0 * (0.5625 * std::cos (0.5 * w) - 0.0625 * std::cos (1.5 * w))));
        }
        return db;
    }

    void process (float* L, float* R, int n)
    {
        const double md = modDepth(), dPh = dsp::twoPi * std::clamp (s.modRate, 0.1f, 10.0f) / fs;
        const bool sat = s.drive > 0.0f;
        const double drive = dsp::dbToGain (18.0 * std::clamp (s.drive, 0.0f, 1.0f));
        const float fb = std::clamp (s.feedback, 0.0f, 1.2f);
        const float mix = std::clamp (s.mix, 0.0f, 1.0f), wid = std::clamp (s.width, 0.0f, 1.5f);
        for (int i = 0; i < n; ++i)
        {
            if ((counter++ & 31) == 0) updateBandwidth (false);
            const float inL = L[i], inR = R[i];
            const double modL = md * std::sin (ph), modR = md * std::cos (ph);
            ph += dPh; if (ph > dsp::twoPi) ph -= dsp::twoPi;
            for (int c = 0; c < 2; ++c) delayCur[c] = target (c) + glideA * (delayCur[c] - target (c));
            const double comp = sat ? 0.5 : 0.0;   // first-order ADAA delays by half a sample
            float yL = (float) recon (0, line[0].read (std::max (1.0, delayCur[0] + modL - comp)));
            float yR = (float) recon (1, line[1].read (std::max (1.0, (s.mode == Mode::PingPong ? delayCur[0] : delayCur[1]) + modR - comp)));
            float wL, wR;
            if (s.mode == Mode::PingPong) { wL = 0.5f * (inL + inR) + fb * yR; wR = fb * yL; }
            else { wL = inL + fb * yL; wR = inR + fb * yR; }
            line[0].push (write (0, wL, drive, sat));
            line[1].push (write (1, wR, drive, sat));
            const float m = 0.5f * (yL + yR), sd = 0.5f * (yL - yR) * wid;
            const float eL = m + sd, eR = m - sd;
            L[i] = inL + mix * (eL - inL);
            R[i] = inR + mix * (eR - inR);
        }
    }

    double rate() const { return fs; }
    double currentBandwidth (int ch) const { return bwSet[ch]; }

private:
    void updateBandwidth (bool force)
    {
        for (int c = 0; c < 2; ++c)
        {
            const double d = (s.mode == Mode::PingPong) ? delayCur[0] : delayCur[c];
            const double fc = bandwidthHz (s.stages, d / fs * 1000.0, fs);
            if (! force && std::abs (fc - bwSet[c]) <= 0.002 * bwSet[c]) continue;
            const auto k1 = dsp::designBiquad (dsp::FilterType::LowPass, fs, fc, detail::kQ1), k2 = dsp::designBiquad (dsp::FilterType::LowPass, fs, fc, detail::kQ2);
            aa[c][0].setCoeffs (k1); aa[c][1].setCoeffs (k2); rc[c][0].setCoeffs (k1); rc[c][1].setCoeffs (k2);
            bwSet[c] = fc;
        }
    }

    double recon (int c, double v) { return rc[c][1].process (rc[c][0].process (v)); }

    float write (int c, float x, double drive, bool sat)
    {
        double v = lc[c].process (x);
        v = aa[c][1].process (aa[c][0].process (v));
        if (! sat)
        {   // linear up to |x| = 2 (exact), then a soft ceiling at 4 so feedback above 100 % stays bounded
            const double a = std::abs (v);
            return (float) (a <= 2.0 ? v : std::copysign (2.0 + 2.0 * std::tanh (0.5 * (a - 2.0)), v));
        }
        const double u = v * drive;
        const double Fu = detail::logcosh (u), du = u - x1[c];
        const double y = std::abs (du) > 1.0e-6 ? (Fu - F1[c]) / du : std::tanh (0.5 * (u + x1[c]));
        x1[c] = u; F1[c] = Fu;
        return (float) (y / drive);
    }

    Settings s;
    double fs = 48000.0, glideA = 0, ph = 0, delayCur[2] {}, bwSet[2] { -1.0, -1.0 };
    unsigned counter = 0;
    detail::Line line[2];
    dsp::Biquad lc[2], aa[2][2], rc[2][2];
    double x1[2] {}, F1[2] {};
    bool configured = false;
};
}
