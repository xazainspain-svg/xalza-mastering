// XAZA MONITOR CALIBRATOR (catalogue 060) - room / headphone correction from a measured frequency response.
//
// Input: a measurement (frequency Hz, level dB) as exported by common measurement software (text, one point per
// line; lines that do not start with two numbers are skipped).
// Design (designCorrectionDb, shared by the engine, the editor curves and the tests):
//   1. measured dB on a 1/48-octave grid 10 Hz .. fs/2 (linear interpolation in log frequency, ends held)
//   2. fractional-octave smoothing (1/3, 1/6, 1/12, 1/24 octave: mean over the window on the grid)
//   3. normalised to its mean over 200 Hz .. 2 kHz
//   4. target = Tilt * log2(f / 1 kHz)
//   5. correction = clamp(target - measured, -Max Cut, +Max Boost) * Amount, faded to 0 dB outside
//      Low .. High over 1/3 octave (raised cosine)
//   6. Safe Gain: whole curve lowered by its maximum when that is above 0 dB (the correction never boosts)
// Filter: FIR of N taps (4096 at <= 50 kHz, 8192 at <= 100 kHz, 16384 above) with that magnitude:
//   Minimum phase (real cepstrum on 4N bins) or Linear phase (zero phase, centred, Tukey taper).
// Convolution: uniformly partitioned overlap-save, P = 256; latency P (Minimum) or N/2 + P (Linear).
// Changes are redesigned on the audio thread at most every 4 partitions and cross-faded over one partition.
#pragma once
#include <xazadsp/XazaDSP.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <complex>
#include <cstdlib>
#include <sstream>
#include <string>
#include <vector>

namespace xaza::mcal
{
using namespace xaza::dsp;
constexpr double pi = 3.14159265358979323846;
constexpr int partition = 256, maxPoints = 4096, gridPerOct = 48;
constexpr double gridLowHz = 10.0;
inline constexpr std::array<double, 4> smoothingOct { 1.0 / 3.0, 1.0 / 6.0, 1.0 / 12.0, 1.0 / 24.0 };

struct Point { double hz = 0.0, db = 0.0; };

struct Params
{
    double amount = 1.0;        // 0..1
    double maxBoostDb = 6.0;    // 0..12
    double maxCutDb = 18.0;     // 0..24
    double tiltDbOct = 0.0;     // -1.5..+1.5 dB/octave around 1 kHz
    int smoothing = 1;          // index into smoothingOct
    double lowHz = 20.0;        // 20..500
    double highHz = 20000.0;    // 2k..20k
    bool linearPhase = false;
    bool safeGain = true;
    bool enabled = true;
};

inline bool sameDesign (const Params& a, const Params& b) noexcept
{
    return exactlyEqual (a.amount, b.amount) && exactlyEqual (a.maxBoostDb, b.maxBoostDb) && exactlyEqual (a.maxCutDb, b.maxCutDb)
        && exactlyEqual (a.tiltDbOct, b.tiltDbOct) && a.smoothing == b.smoothing && exactlyEqual (a.lowHz, b.lowHz)
        && exactlyEqual (a.highHz, b.highHz) && a.linearPhase == b.linearPhase && a.safeGain == b.safeGain && a.enabled == b.enabled;
}

/** Parses "freq dB [...]" lines; sorted, at most maxPoints, frequencies > 0. */
inline std::vector<Point> parseMeasurement (const std::string& text)
{
    std::vector<Point> pts;
    std::istringstream in (text);
    std::string line;
    while (std::getline (in, line) && (int) pts.size() < maxPoints)
    {
        for (auto& c : line) if (c == ',' || c == ';' || c == '\t') c = ' ';
        const char* s = line.c_str();
        char* e1 = nullptr;
        const double f = std::strtod (s, &e1);
        if (e1 == s) continue;
        char* e2 = nullptr;
        const double d = std::strtod (e1, &e2);
        if (e2 == e1 || ! (f > 0.0) || ! std::isfinite (d)) continue;
        pts.push_back ({ f, d });
    }
    std::sort (pts.begin(), pts.end(), [] (const Point& a, const Point& b) { return a.hz < b.hz; });
    return pts;
}

inline int firLength (double fs) { return fs <= 50000.0 ? 4096 : fs <= 100000.0 ? 8192 : 16384; }
inline int gridSize (double fs) { return (int) std::floor (gridPerOct * std::log2 (0.5 * fs / gridLowHz)) + 1; }
inline double gridHz (int i) { return gridLowHz * std::exp2 ((double) i / gridPerOct); }

/** Measured dB at f (linear in log frequency between points, ends held). */
inline double measuredAt (const std::vector<Point>& m, double f)
{
    if (m.empty()) return 0.0;
    if (f <= m.front().hz) return m.front().db;
    if (f >= m.back().hz) return m.back().db;
    const auto it = std::upper_bound (m.begin(), m.end(), f, [] (double v, const Point& p) { return v < p.hz; });
    const Point& b = *it; const Point& a = *(it - 1);
    const double t = std::log (f / a.hz) / std::log (b.hz / a.hz);
    return a.db + t * (b.db - a.db);
}

/** Measured response on the 1/48-octave grid (size gridSize(fs)): smoothed and normalised to its 200 Hz - 2 kHz mean.
    work must hold gridSize doubles. All zeros without a measurement. */
inline void smoothedMeasurementDb (const std::vector<Point>& m, int smoothing, double fs, double* out, double* work)
{
    const int G = gridSize (fs);
    for (int i = 0; i < G; ++i) work[i] = measuredAt (m, gridHz (i));
    const int half = std::max (0, (int) std::lround (0.5 * smoothingOct[(size_t) std::clamp (smoothing, 0, 3)] * gridPerOct));
    for (int i = 0; i < G; ++i)
    {
        double s = 0.0; int c = 0;
        for (int j = std::max (0, i - half); j <= std::min (G - 1, i + half); ++j) { s += work[j]; ++c; }
        out[i] = s / c;
    }
    double ref = 0.0; int nref = 0;
    for (int i = 0; i < G; ++i) if (gridHz (i) >= 200.0 && gridHz (i) <= 2000.0) { ref += out[i]; ++nref; }
    ref = nref > 0 ? ref / nref : 0.0;
    for (int i = 0; i < G; ++i) out[i] -= ref;
}

/** Correction in dB on the 1/48-octave grid (size gridSize(fs)); work must hold 2 * gridSize doubles. */
inline void designCorrectionDb (const std::vector<Point>& m, const Params& p, double fs, std::vector<double>& out, std::vector<double>& work)
{
    const int G = gridSize (fs);
    out.assign ((size_t) G, 0.0);
    if (! p.enabled) return;
    work.resize ((size_t) (2 * G));
    double* sm = work.data() + G;
    smoothedMeasurementDb (m, p.smoothing, fs, sm, work.data());
    double mx = -1.0e9;
    for (int i = 0; i < G; ++i)
    {
        const double f = gridHz (i);
        const double target = p.tiltDbOct * std::log2 (f / 1000.0);
        double c = std::clamp (target - sm[i], -p.maxCutDb, p.maxBoostDb) * std::clamp (p.amount, 0.0, 1.0);
        const double lo = std::log2 (f / p.lowHz), hi = std::log2 (p.highHz / f);   // octaves inside the range
        const double edge = std::min (lo, hi);
        if (edge < 0.0) c *= edge <= -1.0 / 3.0 ? 0.0 : 0.5 + 0.5 * std::cos (pi * (-edge) * 3.0);
        out[(size_t) i] = c;
        mx = std::max (mx, c);
    }
    if (p.safeGain && mx > 0.0) for (auto& v : out) v -= mx;
}

/** Correction dB at an arbitrary frequency (interpolated on the grid). */
inline double correctionAt (const std::vector<double>& grid, double f)
{
    const double x = gridPerOct * std::log2 (std::max (f, gridLowHz) / gridLowHz);
    const int i = std::clamp ((int) x, 0, (int) grid.size() - 1), j = std::min (i + 1, (int) grid.size() - 1);
    const double t = std::clamp (x - i, 0.0, 1.0);
    return grid[(size_t) i] + t * (grid[(size_t) j] - grid[(size_t) i]);
}

/** Uniformly partitioned overlap-save convolver with two kernel sets for cross-fading. */
class PartitionedConvolver
{
public:
    void prepare (int firLen, int partitionSize)
    {
        partition = partitionSize;
        parts = firLen / partition;
        fft.prepare (2 * partition);
        const size_t bins = (size_t) (2 * partition);
        fdl.assign ((size_t) parts * bins, {});
        for (auto& k : kernels) k.assign ((size_t) parts * bins, {});
        prevIn.assign ((size_t) partition, 0.0);
        buf.assign (bins, {});
        acc.assign (bins, {});
        acc2.assign (bins, {});
        head = 0; active = 0; fadePending = false;
    }
    void reset()
    {
        std::fill (fdl.begin(), fdl.end(), std::complex<double> {});
        std::fill (prevIn.begin(), prevIn.end(), 0.0);
        head = 0;
    }
    /** Load a time-domain kernel into the inactive set; immediate = no cross-fade (first load). */
    void load (const std::vector<double>& h, bool immediate)
    {
        const int target = immediate ? active : 1 - active;
        auto& K = kernels[(size_t) target];
        const size_t bins = (size_t) (2 * partition);
        for (int j = 0; j < parts; ++j)
        {
            for (size_t i = 0; i < bins; ++i) buf[i] = i < (size_t) partition ? h[(size_t) (j * partition) + i] : 0.0;
            fft.forward (buf.data());
            std::copy (buf.begin(), buf.end(), K.begin() + (ptrdiff_t) ((size_t) j * bins));
        }
        fadePending = ! immediate;
    }
    /** One partition: in -> out (P samples each). */
    void process (const double* in, double* out)
    {
        const size_t bins = (size_t) (2 * partition);
        for (int i = 0; i < partition; ++i) { buf[(size_t) i] = prevIn[(size_t) i]; buf[(size_t) (i + partition)] = in[i]; }
        std::copy (in, in + partition, prevIn.begin());
        fft.forward (buf.data());
        head = (head + parts - 1) % parts;
        std::copy (buf.begin(), buf.end(), fdl.begin() + (ptrdiff_t) ((size_t) head * bins));
        accumulate (kernels[(size_t) active], acc);
        fft.inverse (acc.data());
        if (! fadePending)
        {
            for (int i = 0; i < partition; ++i) out[i] = acc[(size_t) (i + partition)].real();
            return;
        }
        accumulate (kernels[(size_t) (1 - active)], acc2);
        fft.inverse (acc2.data());
        for (int i = 0; i < partition; ++i)
        {
            const double t = (i + 0.5) / partition;
            out[i] = (1.0 - t) * acc[(size_t) (i + partition)].real() + t * acc2[(size_t) (i + partition)].real();
        }
        active = 1 - active;
        fadePending = false;
    }

private:
    void accumulate (const std::vector<std::complex<double>>& K, std::vector<std::complex<double>>& out)
    {
        const size_t bins = (size_t) (2 * partition);
        std::fill (out.begin(), out.end(), std::complex<double> {});
        for (int j = 0; j < parts; ++j)
        {
            const auto* x = fdl.data() + (size_t) ((head + j) % parts) * bins;
            const auto* k = K.data() + (size_t) j * bins;
            for (size_t i = 0; i < bins; ++i)   // explicit product: no NaN-recovery call per multiply
            {
                const double xr = x[i].real(), xi = x[i].imag(), kr = k[i].real(), ki = k[i].imag();
                out[i] += std::complex<double> (xr * kr - xi * ki, xr * ki + xi * kr);
            }
        }
    }

    Fft fft;
    int partition = 256, parts = 0, head = 0, active = 0;
    bool fadePending = false;
    std::vector<std::complex<double>> fdl, buf, acc, acc2;
    std::array<std::vector<std::complex<double>>, 2> kernels;
    std::vector<double> prevIn;
};

struct Meters
{
    std::atomic<float> inPeakDb { -120.0f }, outPeakDb { -120.0f }, maxCorrDb { 0.0f }, minCorrDb { 0.0f };
    std::atomic<int> designs { 0 };
};

class Engine
{
public:
    void prepare (double sampleRate, int /*maxBlock*/, int numChannels)
    {
        fs = sampleRate; channels = std::clamp (numChannels, 1, 2);
        n = firLength (fs);
        for (auto& c : conv) c.prepare (n, partition);
        bigFft.prepare (4 * n); nFft.prepare (n);
        spec.assign ((size_t) (4 * n), {});
        h.assign ((size_t) n, 0.0);
        grid.reserve ((size_t) gridSize (fs)); gridWork.reserve ((size_t) (2 * gridSize (fs)));
        meas.reserve (maxPoints); pendingMeas.reserve (maxPoints);
        for (auto& b : inBuf) b.assign ((size_t) partition, 0.0);
        for (auto& b : outBuf) b.assign ((size_t) partition, 0.0);
        reset();
    }

    void reset()
    {
        for (auto& c : conv) c.reset();
        for (auto& b : inBuf) std::fill (b.begin(), b.end(), 0.0);
        for (auto& b : outBuf) std::fill (b.begin(), b.end(), 0.0);
        pos = 0; sinceDesign = 1 << 20;
        design (true);
    }

    void setParams (const Params& p) { target = p; }
    void snapParams (const Params& p) { target = cur = p; design (true); }
    /** Copies the points (no allocation past maxPoints); applied at the next partition. */
    void setMeasurement (const std::vector<Point>& m)
    {
        pendingMeas.assign (m.begin(), m.begin() + std::min ((size_t) maxPoints, m.size()));
        measPending = true;
    }
    void applyMeasurementNow() { if (measPending) { meas.swap (pendingMeas); measPending = false; } design (true); }
    int latency() const noexcept { return cur.linearPhase ? n / 2 + partition : partition; }
    int latencyFor (bool linear) const noexcept { return linear ? n / 2 + partition : partition; }
    const std::vector<double>& kernel() const noexcept { return h; }
    const std::vector<double>& correctionGrid() const noexcept { return grid; }
    Meters meters;

    void process (float* const* ch, int numSamples)
    {
        ScopedNoDenormals nd;
        float pkIn = 0.0f, pkOut = 0.0f;
        for (int i = 0; i < numSamples; ++i)
        {
            for (int c = 0; c < channels; ++c)
            {
                pkIn = std::max (pkIn, std::abs (ch[c][i]));
                inBuf[(size_t) c][(size_t) pos] = ch[c][i];
                ch[c][i] = (float) outBuf[(size_t) c][(size_t) pos];
                pkOut = std::max (pkOut, std::abs (ch[c][i]));
            }
            if (++pos == partition)
            {
                pos = 0;
                for (int c = 0; c < channels; ++c) conv[(size_t) c].process (inBuf[(size_t) c].data(), outBuf[(size_t) c].data());
                ++sinceDesign;
                const bool phaseChange = target.linearPhase != cur.linearPhase;
                if (measPending || ! sameDesign (target, cur))
                    if (sinceDesign >= 4 || phaseChange)
                    {
                        if (measPending) { meas.swap (pendingMeas); measPending = false; }
                        const bool immediate = phaseChange;
                        cur = target;
                        design (immediate);
                    }
            }
        }
        meters.inPeakDb.store ((float) gainToDb (std::max (pkIn, 1.0e-6f)), std::memory_order_relaxed);
        meters.outPeakDb.store ((float) gainToDb (std::max (pkOut, 1.0e-6f)), std::memory_order_relaxed);
    }

private:
    void design (bool immediate)
    {
        sinceDesign = 0;
        designCorrectionDb (meas, cur, fs, grid, gridWork);
        double mx = -1.0e9, mn = 1.0e9;
        bool flat = true;
        for (double v : grid) { mx = std::max (mx, v); mn = std::min (mn, v); flat = flat && std::abs (v) < 1.0e-12; }
        meters.maxCorrDb.store ((float) mx); meters.minCorrDb.store ((float) mn);
        std::fill (h.begin(), h.end(), 0.0);
        if (flat)
            h[(size_t) (cur.linearPhase ? n / 2 : 0)] = 1.0;
        else if (! cur.linearPhase)
        {
            const int N = 4 * n;
            for (int k = 0; k <= N / 2; ++k)
            {
                const double lm = std::log (10.0) / 20.0 * correctionAt (grid, k * fs / N);   // ln |H|
                spec[(size_t) k] = lm;
                if (k > 0 && k < N / 2) spec[(size_t) (N - k)] = lm;
            }
            bigFft.inverse (spec.data());                       // real cepstrum
            for (int i = 1; i < N / 2; ++i) spec[(size_t) i] *= 2.0;
            for (int i = N / 2 + 1; i < N; ++i) spec[(size_t) i] = 0.0;
            bigFft.forward (spec.data());
            for (auto& v : spec) v = std::exp (v);
            bigFft.inverse (spec.data());
            const int taper = n / 8;
            for (int i = 0; i < n; ++i)
            {
                const int e = n - 1 - i;
                const double w = e < taper ? 0.5 - 0.5 * std::cos (pi * e / taper) : 1.0;
                h[(size_t) i] = spec[(size_t) i].real() * w;
            }
        }
        else
        {
            for (int k = 0; k <= n / 2; ++k)
            {
                const double mag = std::pow (10.0, correctionAt (grid, k * fs / n) / 20.0);
                spec[(size_t) k] = std::polar (mag, k == n / 2 ? 0.0 : -pi * k);   // centred at n/2
                if (k > 0 && k < n / 2) spec[(size_t) (n - k)] = std::conj (spec[(size_t) k]);
            }
            nFft.inverse (spec.data());
            const int taper = n / 8;
            for (int i = 0; i < n; ++i)
            {
                const int e = std::min (i, n - 1 - i);
                const double w = e < taper ? 0.5 - 0.5 * std::cos (pi * e / taper) : 1.0;
                h[(size_t) i] = spec[(size_t) i].real() * w;
            }
        }
        for (auto& c : conv) c.load (h, immediate);
        meters.designs.fetch_add (1);
    }

    double fs = 48000.0;
    int channels = 2, n = 4096, pos = 0, sinceDesign = 0;
    bool measPending = false;
    Params target, cur;
    std::vector<Point> meas, pendingMeas;
    std::vector<double> grid, gridWork, h;
    std::vector<std::complex<double>> spec;
    Fft bigFft, nFft;
    std::array<PartitionedConvolver, 2> conv;
    std::array<std::vector<double>, 2> inBuf, outBuf;
};
} // namespace xaza::mcal
