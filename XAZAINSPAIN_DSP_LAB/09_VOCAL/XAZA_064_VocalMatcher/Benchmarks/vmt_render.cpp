// Example: synthetic guide and dub phrase (10 syllables; dub moved by up to +-120 ms, stretched +-20 %, 40 cents sharp,
// syllable levels +-6 dB). Timing, pitch and level 100 %.
// Output CSV: time_s,guide_db,dub_db,matched_db,offset_ms,pitch_cents,gain_db (10 ms RMS envelopes, output latency-compensated)
#include "../DSP/VocalMatcherEngine.h"
#include <cstdio>

using namespace xaza::vmt;

static std::vector<float> sing (const double* on, const double* dur, double gain, double semis, double seconds, double fs, const double* lv = nullptr)
{
    static const double F1[] = { 730, 270, 530, 570, 440 }, F2[] = { 1090, 2290, 1840, 840, 1020 };
    const double f0s[] = { 220, 247, 262, 220, 196, 247, 294, 262, 220, 196 };
    std::vector<float> x ((size_t) (seconds * fs), 0.0f);
    for (int s = 0; s < 10; ++s)
    {
        double ph = 0; const double f0 = f0s[s] * std::exp2 (semis / 12.0);
        for (int i = 0; i < (int) (dur[s] * fs); ++i)
        {
            const double t = i / fs, env = std::min ({ 1.0, t / 0.01, (dur[s] - t) / 0.03 });
            ph += f0 / fs; ph -= std::floor (ph);
            double v = 0;
            for (int h = 1; h * f0 < 5000.0; ++h)
                v += (std::exp (-std::pow ((h * f0 - F1[s % 5]) / 150.0, 2)) + 0.5 * std::exp (-std::pow ((h * f0 - F2[s % 5]) / 200.0, 2)) + 0.02)
                     * std::sin (xaza::dsp::twoPi * h * ph) / std::sqrt ((double) h);
            x[(size_t) (on[s] * fs) + (size_t) i] += (float) (gain * (lv ? std::pow (10.0, lv[s] / 20.0) : 1.0) * 0.25 * env * v);
        }
    }
    return x;
}

int main()
{
    const double fs = 48000.0;
    const double durs[] = { 0.22, 0.35, 0.18, 0.40, 0.25, 0.30, 0.20, 0.45, 0.28, 0.33 };
    const double shift[] = { 0.06, -0.08, 0.11, -0.04, 0.09, -0.11, 0.03, 0.12, -0.07, 0.05 };
    const double stretch[] = { 1.1, 0.85, 1.2, 0.9, 1.0, 1.15, 0.8, 0.95, 1.1, 0.88 };
    const double pattern[] = { 0, -6, 4, -3, 5, -5, 2, -2, 6, -4 };
    double on[10], don[10], ddur[10], t = 0.5;
    for (int i = 0; i < 10; ++i) { on[i] = t; don[i] = t + shift[i]; ddur[i] = durs[i] * stretch[i]; t += durs[i] + 0.30 + 0.05 * (i % 4); }
    const auto guide = sing (on, durs, 1.0, 0.0, 8.5, fs), dub = sing (don, ddur, 0.6, 0.4, 8.5, fs, pattern);
    MatchEngine e; e.prepare (fs, 1, 250.0);
    const int n = (int) dub.size();
    auto pass = [&] (bool cap)
    {
        auto y = dub;
        for (int i = 0; i < n; i += 480) { float* io = y.data() + i; const float* g = guide.data() + i; e.process (&io, 1, &g, 1, std::min (480, n - i), i, true, cap, { 1, 1, 1 }); }
        return y;
    };
    pass (true);
    const auto r = computeAlignment (e.capture, AlignSettings {});
    e.setMap (r); e.reset();
    auto y = pass (false);
    y.erase (y.begin(), y.begin() + e.getLatency()); y.resize ((size_t) n, 0.0f);
    auto db = [&] (const std::vector<float>& x, int k) { double s = 1e-12; for (int j = 0; j < 480; ++j) s += (double) x[(size_t) (k * 480 + j)] * x[(size_t) (k * 480 + j)]; return 10 * std::log10 (s / 480); };
    std::printf ("time_s,guide_db,dub_db,matched_db,offset_ms,pitch_cents,gain_db\n");
    for (int k = 0; k < n / 480; ++k)
    {
        const double ts = (k + 0.5) * 0.01, f = ts * kFps - r.f0;
        const bool in = f >= 0 && f < (double) r.offset.size();
        const double off = in ? r.offset[(size_t) f] * 10.0 : 0.0, pc = in ? r.pitch[(size_t) f] * 100.0 : 0.0, gd = in ? r.gain[(size_t) f] : 0.0;
        std::printf ("%.3f,%.2f,%.2f,%.2f,%.2f,%.1f,%.2f\n", ts, db (guide, k), db (dub, k), db (y, k), off, pc, gd);
    }
    return 0;
}
