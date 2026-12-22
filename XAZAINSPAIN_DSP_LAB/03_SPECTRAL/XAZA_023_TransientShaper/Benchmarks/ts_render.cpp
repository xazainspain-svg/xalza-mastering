// Renders one percussive hit (instant onset, 80 ms decay) through four settings and prints the envelope (1 ms RMS).
// Output CSV: time_ms,input_db,attack_plus_db,attack_minus_db,sustain_plus_db,sustain_minus_db
#include "../DSP/TransientShaperEngine.h"
#include <cstdio>
#include <vector>

int main()
{
    using namespace xaza::transient;
    const double fs = 48000.0; const int n = (int) (0.4 * fs), pre = (int) (0.05 * fs);
    std::vector<float> in ((size_t) (n + pre), 0.0f);
    for (int i = 0; i < n; ++i) { const double t = i / fs; in[(size_t) (pre + i)] = (float) (0.5 * std::exp (-t / 0.08) * (0.6 * std::sin (twoPi * 1000.0 * t) + 0.4 * std::sin (twoPi * 3100.0 * t))); }
    auto render = [&] (double a, double s) {
        Engine e; e.prepare (fs, 480, 2); Params p; p.attack = a; p.sustain = s; e.snapParams (p);
        std::vector<float> l = in, r = in;
        for (int pos = 0; pos < (int) l.size(); pos += 480) { const int len = std::min (480, (int) l.size() - pos); float* c[2] = { l.data() + pos, r.data() + pos }; e.process (c, len); }
        return l; };
    const auto ap = render (1, 0), am = render (-1, 0), sp = render (0, 1), sm = render (0, -1);
    auto env = [&] (const std::vector<float>& x, int k) { double s = 0; for (int i = 0; i < 48; ++i) s += (double) x[(size_t) (k + i)] * x[(size_t) (k + i)]; return powerToDb (s / 48, -120.0); };
    std::printf ("time_ms,input_db,attack_plus_db,attack_minus_db,sustain_plus_db,sustain_minus_db\n");
    for (int k = pre - 48 * 5; k + 48 <= (int) in.size(); k += 48)
        std::printf ("%.0f,%.2f,%.2f,%.2f,%.2f,%.2f\n", (k - pre) / 48.0, env (in, k), env (ap, k), env (am, k), env (sp, k), env (sm, k));
    return 0;
}
