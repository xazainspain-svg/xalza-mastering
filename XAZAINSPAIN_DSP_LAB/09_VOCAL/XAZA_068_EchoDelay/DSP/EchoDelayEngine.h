// XAZA ECHO DELAY - engine (catalogue 068). Character echo:
//  - modes Single (one delay per channel), Dual (independent L/R times), Ping-Pong (mono in, echoes alternate L/R),
//  - feedback loop with low cut / high cut (2nd order), a character stage (Clean, Tape, Analog, Lo-Fi:
//    saturation curve with first-order antiderivative anti-aliasing + fixed bandwidth) and drive,
//  - wow (0.55 Hz) and flutter (6.5 Hz) delay modulation specified as peak pitch deviation,
//  - delay-time changes glide (one-pole, 80 ms) like a moving tape head, ducking of the echoes by the input level.
// Original design: no code, tunings, curves or presets of any product are used.
#pragma once
#include <xazadsp/XazaDSP.h>
#include <algorithm>
#include <cmath>
#include <vector>

namespace xaza::ech
{
enum class Mode { Single = 0, Dual, PingPong };
enum class Character { Clean = 0, Tape, Analog, LoFi };

struct Settings
{
    Mode mode = Mode::Single;
    Character character = Character::Tape;
    float timeMsL = 375.0f, timeMsR = 375.0f;   // 1..4000 (R used in Dual only)
    float feedback = 0.4f;     // 0..1 (loop gain at mid frequencies)
    float lowCut = 80.0f;      // 20..2000 Hz, <= 20.5 = off
    float highCut = 8000.0f;   // 1k..20k, >= 19.9k = off
    float drive = 0.3f;        // 0..1 -> 0..24 dB into the character curve (ignored by Clean); the curve is scaled
                               // back by the same amount, so small signals keep their level and the saturation
                               // point drops to -24 * drive dBFS
    float wow = 0.2f;          // 0..1 -> peak pitch deviation 0..0.5 %
    float flutter = 0.2f;      // 0..1 -> peak pitch deviation 0..0.15 %
    float ducking = 0.0f;      // 0..1 -> up to 24 dB echo reduction at 0 dBFS input
    float width = 1.0f;        // 0..1.5 (echo M/S width)
    float mix = 0.3f;          // 0..1
};

namespace detail
{
constexpr double kMaxDelaySec = 4.0;
constexpr double kWowHz = 0.55, kFlutterHz = 6.5, kWowPitch = 0.005, kFlutterPitch = 0.0015;
constexpr double kGlideSec = 0.08;
constexpr double kCharLpHz[4] = { 0.0, 12000.0, 8000.0, 4000.0 };   // fixed bandwidth per character (0 = none)

// character curves (unity slope at 0) and their antiderivatives
inline double curve (Character c, double x)
{
    switch (c)
    {
        case Character::Tape:   return std::tanh (x);
        case Character::Analog: { constexpr double b = 0.25; return std::tanh (x + b) - std::tanh (b); }   // asymmetric -> even harmonics
        case Character::LoFi:   return x / std::sqrt (1.0 + x * x);
        default:                                                                                     // Clean: identity up to |x| = 2, soft ceiling 4
        {
            const double a = std::abs (x);
            return a <= 2.0 ? x : std::copysign (2.0 + 2.0 * std::tanh (0.5 * (a - 2.0)), x);
        }
    }
}
inline double logcosh (double x) { const double a = std::abs (x); return a + std::log1p (std::exp (-2.0 * a)) - 0.6931471805599453; }
inline double anti (Character c, double x)
{
    switch (c)
    {
        case Character::Tape:   return logcosh (x);
        case Character::Analog: { constexpr double b = 0.25; return logcosh (x + b) - std::tanh (b) * x; }
        case Character::LoFi:   return std::sqrt (1.0 + x * x);
        default:                return 0.5 * x * x;   // unused (Clean has no ADAA)
    }
}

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

class EchoEngine
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        for (auto& l : line) l.prepare ((int) std::ceil ((detail::kMaxDelaySec + 0.01) * fs) + 8);
        glideA = std::exp (-1.0 / (detail::kGlideSec * fs));
        duckAtt = std::exp (-1.0 / (0.005 * fs)); duckRel = std::exp (-1.0 / (0.25 * fs));
        configured = false;
        reset();
    }

    void reset()
    {
        for (auto& l : line) l.clear();
        for (int c = 0; c < 2; ++c) { lc[c].reset(); hc[c].reset(); cl[c].reset(); x1[c] = 0; F1[c] = 0; }
        phW = phF = 0; env = 0;
        delayCur[0] = target (0); delayCur[1] = target (1);
    }

    void setSettings (const Settings& ns)
    {
        const bool filt = ! configured || ns.lowCut != s.lowCut || ns.highCut != s.highCut || ns.character != s.character;
        const bool charChanged = configured && ns.character != s.character;
        s = ns;
        if (filt)
        {
            for (int c = 0; c < 2; ++c)
            {
                lc[c].setCoeffs (s.lowCut > 20.5f ? dsp::designBiquad (dsp::FilterType::HighPass, fs, s.lowCut) : dsp::BiquadCoeffs {});
                hc[c].setCoeffs (s.highCut < 19900.0f ? dsp::designBiquad (dsp::FilterType::LowPass, fs, std::min ((double) s.highCut, 0.45 * fs)) : dsp::BiquadCoeffs {});
                const double ch = detail::kCharLpHz[(int) s.character];
                cl[c].setCoeffs (ch > 0 && ch < 0.45 * fs ? dsp::designBiquad (dsp::FilterType::LowPass, fs, ch, 0.6) : dsp::BiquadCoeffs {});
            }
        }
        if (charChanged) for (int c = 0; c < 2; ++c) F1[c] = detail::anti (s.character, x1[c]);
        if (! configured) { delayCur[0] = target (0); delayCur[1] = target (1); configured = true; }
    }

    /** Delay time per channel in samples that the controls ask for (Ping-Pong and Single use the L time). */
    double target (int ch) const
    {
        const double ms = (s.mode == Mode::Dual && ch == 1) ? s.timeMsR : s.timeMsL;
        return std::clamp (ms, 1.0, detail::kMaxDelaySec * 1000.0) * 0.001 * fs;
    }

    /** Peak delay modulation (samples) of wow and flutter: pitch deviation p at rate f -> amplitude p / (2 pi f). */
    double wowDepth() const { return s.wow * detail::kWowPitch / (dsp::twoPi * detail::kWowHz) * fs; }
    double flutterDepth() const { return s.flutter * detail::kFlutterPitch / (dsp::twoPi * detail::kFlutterHz) * fs; }

    /** Magnitude (dB) of one pass through the loop filters (low cut, high cut, character bandwidth) at hz. */
    static double passDb (const Settings& s, double hz, double fs)
    {
        double db = 0;
        if (s.lowCut > 20.5f) db += dsp::designBiquad (dsp::FilterType::HighPass, fs, s.lowCut).magnitudeDb (hz, fs);
        if (s.highCut < 19900.0f) db += dsp::designBiquad (dsp::FilterType::LowPass, fs, std::min ((double) s.highCut, 0.45 * fs)).magnitudeDb (hz, fs);
        const double ch = detail::kCharLpHz[(int) s.character];
        if (ch > 0 && ch < 0.45 * fs) db += dsp::designBiquad (dsp::FilterType::LowPass, fs, ch, 0.6).magnitudeDb (hz, fs);
        if (s.character != Character::Clean)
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
        const double wd = wowDepth(), fd = flutterDepth();
        const double dW = dsp::twoPi * detail::kWowHz / fs, dF = dsp::twoPi * detail::kFlutterHz / fs;
        const double drive = s.character == Character::Clean ? 1.0 : dsp::dbToGain (24.0 * s.drive);
        const bool adaa = s.character != Character::Clean;
        const float fb = std::clamp (s.feedback, 0.0f, 1.0f);
        const double duckMax = 24.0 * std::clamp (s.ducking, 0.0f, 1.0f);
        const float mix = std::clamp (s.mix, 0.0f, 1.0f), wid = std::clamp (s.width, 0.0f, 1.5f);
        for (int i = 0; i < n; ++i)
        {
            const float inL = L[i], inR = R[i];
            // modulation (one tape transport: both heads move together; the right one in quadrature for width)
            const double modL = wd * std::sin (phW) + fd * std::sin (phF);
            const double modR = wd * std::sin (phW + 0.9) + fd * std::sin (phF + 1.7);
            phW += dW; if (phW > dsp::twoPi) phW -= dsp::twoPi;
            phF += dF; if (phF > dsp::twoPi) phF -= dsp::twoPi;
            for (int c = 0; c < 2; ++c) delayCur[c] = target (c) + glideA * (delayCur[c] - target (c));
            const double comp = adaa ? 0.5 : 0.0;   // first-order ADAA delays by half a sample
            float yL = line[0].read (std::max (1.0, delayCur[0] + modL - comp));
            float yR = line[1].read (std::max (1.0, (s.mode == Mode::PingPong ? delayCur[0] : delayCur[1]) + modR - comp));
            float wL, wR;
            if (s.mode == Mode::PingPong) { wL = 0.5f * (inL + inR) + fb * yR; wR = fb * yL; }
            else { wL = inL + fb * yL; wR = inR + fb * yR; }
            line[0].push (shape (0, wL, drive, adaa));
            line[1].push (shape (1, wR, drive, adaa));
            // ducking by the input peak level
            const float pk = std::max (std::abs (inL), std::abs (inR));
            env = pk > env ? pk + duckAtt * (env - pk) : pk + duckRel * (env - pk);
            float g = 1.0f;
            if (duckMax > 0)
            {
                const double edb = dsp::gainToDb (std::max (1.0e-6f, env));
                g = (float) dsp::dbToGain (-duckMax * std::clamp ((edb + 40.0) / 40.0, 0.0, 1.0));
            }
            const float m = 0.5f * (yL + yR), sd = 0.5f * (yL - yR) * wid;
            const float eL = (m + sd) * g, eR = (m - sd) * g;
            L[i] = inL + mix * (eL - inL);
            R[i] = inR + mix * (eR - inR);
        }
    }

    double rate() const { return fs; }

private:
    float shape (int c, float x, double drive, bool adaa)
    {
        double v = lc[c].process (x);
        v = hc[c].process (v);
        v = cl[c].process (v);
        const double u = v * drive;
        double y;
        if (adaa)
        {
            const double Fu = detail::anti (s.character, u), du = u - x1[c];
            y = std::abs (du) > 1.0e-6 ? (Fu - F1[c]) / du : detail::curve (s.character, 0.5 * (u + x1[c]));
            x1[c] = u; F1[c] = Fu;
        }
        else y = detail::curve (s.character, u);
        return (float) (y / drive);
    }

    Settings s;
    double fs = 48000.0, glideA = 0, duckAtt = 0, duckRel = 0, phW = 0, phF = 0, delayCur[2] {};
    float env = 0;
    detail::Line line[2];
    dsp::Biquad lc[2], hc[2], cl[2];
    double x1[2] {}, F1[2] {};
    bool configured = false;
};
}
