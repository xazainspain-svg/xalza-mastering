// Dynamic bell 3.15 kHz (Q 2, threshold -30, ratio 3, range -6, attack 5 ms, release 120 ms) on a tone that
// alternates between -40 and -10 dBFS every 0.5 s. Output CSV: time_s,input_db,offset_db,static_db
#include "../DSP/DynamicEqEngine.h"
#include <cmath>
#include <cstdio>
#include <vector>

int main()
{
    using namespace xaza::dyq;
    const double fs = 48000.0;
    Params p;
    auto& b = p.bands[0];
    b.on = true; b.type = BandType::Bell; b.freq = 3150.0; b.q = 2.0; b.dynamic = true;
    b.thresholdDb = -30.0; b.ratio = 3.0; b.rangeDb = -6.0; b.attackMs = 5.0; b.releaseMs = 120.0;
    Engine e; e.prepare (fs, 32, 2); e.snapParams (p);
    std::printf ("time_s,input_db,offset_db,formula_db\n");
    float buf[2][32];
    for (int s = 0; s < (int) (3.0 * fs); s += 32)
    {
        const double inDb = std::fmod (s / fs, 1.0) < 0.5 ? -40.0 : -10.0, a = dbToGain (inDb);
        for (int i = 0; i < 32; ++i) buf[0][i] = buf[1][i] = (float) (a * std::sin (twoPi * 3150.0 * (s + i) / fs));
        float* ch[2] = { buf[0], buf[1] };
        e.process (ch, 32);
        if (s % 96 == 0) std::printf ("%.4f,%.1f,%.4f,%.4f\n", s / fs, inDb, e.currentOffsetDb (0), dynamicOffsetDb (b, inDb - 3.0103));
    }
    return 0;
}
