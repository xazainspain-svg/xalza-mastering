// Renders documentation data at 48 kHz:
//  render.csv: hz, predicted and measured RT60 (4th-order bands) for Hall 2.5 s, low x1.5 @250 Hz, high x0.5 @4 kHz
//  ir.csv: ms, left, right of the first 300 ms of the Studio impulse response (image-source reflections + build-up)
#include "../DSP/DenseReverbEngine.h"
#include <cstdio>
#include <string>

using namespace xaza::drv;

static std::vector<double> band (const std::vector<float>& x, double fc, double fs)
{
    const double q = 1.4, w = 2 * xaza::dsp::pi * fc / fs, al = std::sin (w) / (2 * q), a0 = 1 + al;
    const double b0 = al / a0, b2 = -al / a0, a1 = -2 * std::cos (w) / a0, a2 = (1 - al) / a0;
    std::vector<double> y (x.size()); double x1 = 0, x2 = 0, y1 = 0, y2 = 0;
    for (size_t i = 0; i < x.size(); ++i) { const double v = b0 * x[i] + b2 * x2 - a1 * y1 - a2 * y2; x2 = x1; x1 = x[i]; y2 = y1; y1 = v; y[i] = v; }
    return y;
}

static std::vector<double> band4 (const std::vector<float>& x, double fc, double fs)
{
    const auto y = band (x, fc, fs); std::vector<float> f (y.begin(), y.end()); return band (f, fc, fs);
}

static double rt60 (const std::vector<double>& h, double fs)
{
    std::vector<double> e (h.size() + 1, 0.0);
    for (size_t i = h.size(); i-- > 0;) e[i] = e[i + 1] + h[i] * h[i];
    int i5 = -1, i25 = -1;
    for (size_t i = 0; i < h.size(); ++i) { const double db = 10 * std::log10 (e[i] / e[0] + 1e-300); if (i5 < 0 && db <= -5) i5 = (int) i; if (db <= -25) { i25 = (int) i; break; } }
    return i5 < 0 || i25 < 0 ? -1.0 : 3.0 * (i25 - i5) / fs;
}

int main (int argc, char** argv)
{
    const std::string dir = argc > 1 ? argv[1] : ".";
    const double fs = 48000.0;
    auto impulse = [&] (Settings s, double secs)
    {
        s.mix = 1.0f; ReverbEngine e; e.prepare (fs);
        std::vector<float> l ((size_t) (secs * fs), 0.0f), r = l; l[0] = r[0] = 1.0f;
        for (size_t i = 0; i < l.size(); i += 512) { float* p[2] = { l.data() + i, r.data() + i }; e.process (p, 2, (int) std::min<size_t> (512, l.size() - i), s); }
        return std::make_pair (l, r);
    };
    Settings s; s.space = Space::Hall; s.decaySec = 2.5f; s.lowMult = 1.5f; s.highMult = 0.5f; s.earlyLevel = 0.0f;
    auto [l, r] = impulse (s, 8.0);
    std::vector<float> m (l.size()); for (size_t i = 0; i < m.size(); ++i) m[i] = 0.5f * (l[i] + r[i]);
    if (FILE* f = std::fopen ((dir + "/render.csv").c_str(), "w"))
    {
        std::fprintf (f, "hz,rt60_predicted_s,rt60_measured_s\n");
        for (double hz : { 63.0, 125.0, 250.0, 500.0, 1000.0, 2000.0, 4000.0, 8000.0, 16000.0 })
            std::fprintf (f, "%.0f,%.3f,%.3f\n", hz, ReverbEngine::rt60At (s, hz, fs), rt60 (band4 (m, hz, fs), fs));
        std::fclose (f);
    }
    Settings room; room.space = Space::Studio; room.decaySec = 1.0f; room.earlyLevel = 1.0f; room.lateLevel = 0.6f;
    auto [il, ir] = impulse (room, 0.3);
    if (FILE* f = std::fopen ((dir + "/ir.csv").c_str(), "w"))
    {
        std::fprintf (f, "ms,left,right\n");
        for (size_t i = 0; i < il.size(); ++i) std::fprintf (f, "%.4f,%.6f,%.6f\n", i / fs * 1000.0, il[i], ir[i]);
        std::fclose (f);
    }
    std::printf ("[MEDIDO] render written\n");
    return 0;
}
