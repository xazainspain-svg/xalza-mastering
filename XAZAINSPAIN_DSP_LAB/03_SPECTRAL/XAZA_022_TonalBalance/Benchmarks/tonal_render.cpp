// White noise (+3.01 dB/oct in 1/3-octave bands), 10 s, default settings (target -3 dB/oct, amount 50 %, boost 4 / cut 6)
// and amount 100 % with limits 12 dB. Prints per band: centre, input, output (default), output (100 %), applied (default)
// band levels in dB of the last 65536 samples, aligned to the 1 kHz band. Output CSV header below.
#include "../DSP/TonalBalanceEngine.h"
#include <cstdio>
#include <vector>

using namespace xaza::tonal;

static std::vector<double> bandsOf (const std::vector<float>& x, int from, double fs)
{
    const int M = 65536; Fft f; f.prepare (M); auto win = window::hann (M, true);
    std::vector<double> buf ((size_t) M); std::vector<std::complex<double>> X ((size_t) M / 2 + 1);
    for (int i = 0; i < M; ++i) buf[(size_t) i] = x[(size_t) (from + i)] * win[(size_t) i];
    f.forwardReal (buf.data(), X.data());
    std::vector<double> out;
    for (int b = 0; b < maxBands; ++b)
    {
        const double lo = bandCentre (b) * std::exp2 (-1.0 / 6.0), hi = bandCentre (b) * std::exp2 (1.0 / 6.0);
        double s = 0; for (int k = (int) std::ceil (lo * M / fs); k < hi * M / fs && k <= M / 2; ++k) s += std::norm (X[(size_t) k]);
        out.push_back (10.0 * std::log10 (s + 1.0e-30));
    }
    return out;
}

int main()
{
    const double fs = 48000.0; const int n = (int) (10 * fs);
    std::vector<float> l ((size_t) n), r ((size_t) n);
    unsigned long long seed = 7;
    auto u = [&seed] { seed = seed * 6364136223846793005ULL + 1442695040888963407ULL; return (double) (seed >> 11) / 9007199254740992.0 - 0.5; };
    for (int i = 0; i < n; ++i) { l[(size_t) i] = (float) (0.02 * (u() + u() + u() + u())); r[(size_t) i] = (float) (0.02 * (u() + u() + u() + u())); }
    auto render = [&] (const Params& p, std::vector<double>& applied) {
        auto a = l, b = r; Engine e; e.prepare (fs, 2); e.snapParams (p);
        for (int pos = 0; pos < n; pos += 480) { float* c[2] = { a.data() + pos, b.data() + pos }; e.process (c, std::min (480, n - pos)); }
        applied.clear(); for (int k = 0; k < e.numBands(); ++k) applied.push_back (e.appliedBandDb (k));
        return a; };
    std::vector<double> apDef, apFull;
    const auto outDef = render (Params {}, apDef);
    Params full; full.amount = 1.0; full.maxBoostDb = 12; full.maxCutDb = 12;
    const auto outFull = render (full, apFull);
    const int N = Engine::fftSizeFor (fs);
    const auto bi = bandsOf (l, n - 65536 - N, fs), bd = bandsOf (outDef, n - 65536, fs), bf = bandsOf (outFull, n - 65536, fs);
    std::printf ("band_hz,input_db,output_default_db,output_amount100_db,applied_default_db,target_db\n");
    for (size_t b = 0; b < apDef.size(); ++b)
        std::printf ("%.1f,%.3f,%.3f,%.3f,%.3f,%.3f\n", bandCentre ((int) b), bi[b] - bi[17], bd[b] - bd[17], bf[b] - bf[17], apDef[b], -3.0 * std::log2 (bandCentre ((int) b) / 1000.0));
    return 0;
}
