// Render: gain applied to B over time, Short-Term vs Integrated match. A = pink noise at a constant level;
// B = pink noise 6 dB louder for 0-10 s, then 6 dB quieter than A for 10-20 s, then silent 20-24 s.
// Output: match_gain.csv  time_s,gain_short_term_db,gain_integrated_db
#include "../DSP/ABCompareEngine.h"
#include <cstdio>
#include <vector>

int main()
{
    using namespace xaza::abc;
    const double fs = 48000.0; const int M = 1 << 16, total = (int) (24 * fs), block = 480;
    auto pink = [&] (unsigned long long seed)
    {
        Fft t; t.prepare (M);
        std::vector<std::complex<double>> X ((size_t) M / 2 + 1);
        auto u = [&seed] { seed = seed * 6364136223846793005ULL + 1442695040888963407ULL; return (double) (seed >> 11) / 9007199254740992.0; };
        for (int k = 1; k <= M / 2; ++k) { const double f = k * fs / M; if (f >= 20.0 && f <= 20000.0) X[(size_t) k] = std::polar (1.0 / std::sqrt (f), twoPi * u()); }
        std::vector<double> x ((size_t) M); t.inverseReal (X.data(), x.data());
        double pk = 0; for (double v : x) pk = std::max (pk, std::abs (v));
        std::vector<float> o ((size_t) total); for (size_t i = 0; i < o.size(); ++i) o[i] = (float) (0.2 * x[i % (size_t) M] / pk);
        return o;
    };
    const auto aL0 = pink (1), aR0 = pink (2); auto bL = pink (3), bR = pink (4);
    for (int i = 0; i < total; ++i)
    {
        const double t = i / fs, k = t < 10.0 ? dbToGain (6.0) : (t < 20.0 ? dbToGain (-6.0) : 0.0);
        bL[(size_t) i] = (float) (bL[(size_t) i] * k); bR[(size_t) i] = (float) (bR[(size_t) i] * k);
    }
    Engine st, in; st.prepare (fs, 2); in.prepare (fs, 2);
    Params p; p.listen = Listen::B; p.match = Match::ShortTerm; st.snapParams (p); p.match = Match::Integrated; in.snapParams (p);
    auto l1 = aL0, r1 = aR0, l2 = aL0, r2 = aR0;
    FILE* o = std::fopen ("match_gain.csv", "w"); std::fprintf (o, "time_s,gain_short_term_db,gain_integrated_db\n");
    for (int pos = 0; pos < total; pos += block)
    {
        float* m1[2] = { l1.data() + pos, r1.data() + pos }; float* m2[2] = { l2.data() + pos, r2.data() + pos };
        const float* rf[2] = { bL.data() + pos, bR.data() + pos };
        st.process (m1, rf, 2, block); in.process (m2, rf, 2, block);
        if ((pos / block) % 10 == 0) std::fprintf (o, "%.2f,%.3f,%.3f\n", (pos + block) / fs, st.gainB.load(), in.gainB.load());
    }
    std::fclose (o);
    std::printf ("end: short-term %+.2f dB, integrated %+.2f dB\n", st.gainB.load(), in.gainB.load());
    return 0;
}
