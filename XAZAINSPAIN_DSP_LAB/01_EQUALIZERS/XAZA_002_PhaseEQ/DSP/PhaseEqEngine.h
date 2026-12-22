// XAZA PHASE EQ (catalogue 002) - mastering EQ with selectable phase behaviour.
//
//   Minimum : magnitude-matched biquads (XazaDSP MatchedFilter), latency 0.
//   Linear  : FIR whose magnitude is the Minimum curve sampled on N/2+1 bins and whose phase is
//             a pure delay of N/2 samples (constant group delay). Latency N/2 + P.
//   Mixed   : same FIR, phase = blend * (unwrapped phase of the Minimum curve). blend 0 = Linear,
//             blend 1 = the Minimum filter itself (delayed by N/2). Pre-ringing scales with
//             (1 - blend). Latency N/2 + P (same as Linear).
//
// Processing is always Mid/Side internally (M = (L+R)/2, S = (L-R)/2): every band is routed to
// Stereo (both paths), Mid or Side. With only Stereo bands the result equals L/R processing.
// FIR: uniformly partitioned overlap-save convolution, P = N/32 (256 at 44.1/48 kHz), FFT 2P; new
// kernels (at most one every ~20 ms while parameters move) are cross-faded over one partition.
#pragma once
#include <xazadsp/XazaDSP.h>
#include <array>
#include <atomic>
#include <complex>
#include <vector>

namespace xaza::phq
{
using namespace xaza::dsp;

inline constexpr int numBands = 6, maxSections = 4, partitionsPerFir = 32;
inline constexpr double minFreq = 10.0, maxFreq = 30000.0;
inline constexpr int slopesDbPerOct[] = { 12, 24, 36, 48 };

enum class BandType { Bell, LowShelf, HighShelf, LowCut, HighCut, Notch };
enum class Route { Stereo, Mid, Side };
enum class Mode { Minimum, Linear, Mixed };

struct Band
{
    bool on = false;
    BandType type = BandType::Bell;
    double freq = 1000.0, gainDb = 0.0, q = 0.707;
    int slope = 1;                 // cuts: index into slopesDbPerOct
    Route route = Route::Stereo;
};

struct Params
{
    std::array<Band, numBands> bands {};
    Mode mode = Mode::Minimum;
    double blend = 0.5;            // Mixed only, 0..1
    double outputDb = 0.0;
};

struct Sections
{
    std::array<BiquadCoeffs, maxSections> c {};
    int count = 0;
};

inline BiquadCoeffs matchedOr (const analog::Prototype& p, double fs, double fc, FilterType fb, double q, double g)
{
    BiquadCoeffs c;
    if (designMatched (p, fs, fc, c)) return c;
    return designBiquad (fb, fs, fc, q, g);
}

inline bool usesGain (BandType t) { return t == BandType::Bell || t == BandType::LowShelf || t == BandType::HighShelf; }

/** Sections of one band (bell cut = exact inverse of the matched boost, so +g and -g cancel). */
inline void designBand (const Band& b, double fs, Sections& out)
{
    out.count = 0;
    const double f = std::clamp (b.freq, minFreq, std::min (maxFreq, 0.49 * fs)), q = std::clamp (b.q, 0.1, 30.0), g = b.gainDb;
    auto add = [&] (const BiquadCoeffs& c) { if (out.count < maxSections) out.c[(size_t) out.count++] = c; };
    if (! b.on) return;
    const bool flat = std::abs (g) < 1.0e-9;
    switch (b.type)
    {
        case BandType::Bell:
            if (flat) return;
            if (g > 0.0) add (matchedOr (analog::bell (g, q), fs, f, FilterType::Bell, q, g));
            else
            {
                const auto c = matchedOr (analog::bell (-g, q), fs, f, FilterType::Bell, q, -g);
                const BiquadCoeffs inv { 1.0 / c.b0, c.a1 / c.b0, c.a2 / c.b0, c.b1 / c.b0, c.b2 / c.b0 };
                add (inv.isStable() ? inv : designBiquad (FilterType::Bell, fs, f, q, g));
            }
            return;
        case BandType::LowShelf:  if (! flat) add (matchedOr (analog::lowShelf (g, q), fs, f, FilterType::LowShelf, q, g)); return;
        case BandType::HighShelf: if (! flat) add (matchedOr (analog::highShelf (g, q), fs, f, FilterType::HighShelf, q, g)); return;
        case BandType::Notch:     add (designBiquad (FilterType::Notch, fs, f, q)); return;
        case BandType::LowCut:
        case BandType::HighCut:
        {
            const bool hp = b.type == BandType::LowCut;
            const int order = slopesDbPerOct[std::clamp (b.slope, 0, 3)] / 6;
            for (int k = 1; k <= order / 2; ++k)
            {
                const double qk = order == 2 ? q : 1.0 / (2.0 * std::cos ((2.0 * k - 1.0) * pi / (2.0 * order)));
                add (matchedOr (hp ? analog::highPass2 (qk) : analog::lowPass2 (qk), fs, f, hp ? FilterType::HighPass : FilterType::LowPass, qk, 0.0));
            }
            return;
        }
    }
}

inline bool bandOnPath (const Band& b, int path) { return b.route == Route::Stereo || (path == 0 ? b.route == Route::Mid : b.route == Route::Side); }

/** Complex response of the Minimum curve on a path (0 = Mid, 1 = Side), without output gain. */
inline std::complex<double> response (const Params& p, double fs, double f, int path)
{
    std::complex<double> h { 1.0, 0.0 };
    for (const auto& b : p.bands)
    {
        if (! b.on || ! bandOnPath (b, path)) continue;
        Sections s; designBand (b, fs, s);
        for (int i = 0; i < s.count; ++i) h *= s.c[(size_t) i].response (f, fs);
    }
    return h;
}

inline double responseDb (const Params& p, double fs, double f, int path = 0) { return gainToDb (std::abs (response (p, fs, f, path))) + p.outputDb; }

/** FIR length for a sample rate (power of two, ~85 ms). */
inline int firLength (double fs) { return fs <= 50000.0 ? 8192 : fs <= 100000.0 ? 16384 : 32768; }

/** Kernel design shared by the engine and the tests: magnitude of the Minimum curve, phase
    blend * unwrapped(arg H) - w N/2, Tukey taper on the outer 1/8 of each side. */
inline void designKernel (const Params& p, double fs, int path, int n, double blend, std::vector<double>& h,
                          std::vector<std::complex<double>>& work, Fft& fft, const std::vector<std::complex<double>>* zTable = nullptr)
{
    work.assign ((size_t) n, {});
    double prev = 0.0, unwrapped = 0.0;
    std::array<Sections, numBands> secs;
    for (int b = 0; b < numBands; ++b)
        if (p.bands[(size_t) b].on && bandOnPath (p.bands[(size_t) b], path)) designBand (p.bands[(size_t) b], fs, secs[(size_t) b]);
    for (int k = 0; k <= n / 2; ++k)
    {
        // z^-1 at bin k (from the table when given: no trigonometry per section)
        const std::complex<double> z1 = zTable != nullptr ? (*zTable)[(size_t) k] : std::polar (1.0, -twoPi * k / n), z2 = z1 * z1;
        std::complex<double> hk { 1.0, 0.0 };
        for (const auto& s : secs)
            for (int i = 0; i < s.count; ++i)
            {
                const auto& c = s.c[(size_t) i];
                hk *= (c.b0 + c.b1 * z1 + c.b2 * z2) / (1.0 + c.a1 * z1 + c.a2 * z2);
            }
        const double ph = std::arg (hk);
        if (k == 0) unwrapped = ph;
        else
        {
            double d = ph - prev;
            while (d > pi) d -= twoPi;
            while (d < -pi) d += twoPi;
            unwrapped += d;
        }
        prev = ph;
        const double phase = (k == n / 2 ? 0.0 : blend * unwrapped) - pi * k;   // -w n/2 = -pi k ; Nyquist bin kept real
        work[(size_t) k] = std::polar (std::abs (hk), phase);
        if (k > 0 && k < n / 2) work[(size_t) (n - k)] = std::conj (work[(size_t) k]);
    }
    fft.inverse (work.data());
    h.resize ((size_t) n);
    const int taper = n / 8;
    for (int i = 0; i < n; ++i)
    {
        double w = 1.0;
        const int e = std::min (i, n - 1 - i);
        if (e < taper) w = 0.5 - 0.5 * std::cos (pi * e / taper);
        h[(size_t) i] = work[(size_t) i].real() * w;
    }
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

struct Meters { std::atomic<float> inPeakDb { -120.0f }, outPeakDb { -120.0f }; };   // per process() call

class Engine
{
public:
    static constexpr int chunk = 32;

    void prepare (double sampleRate, int /*maxBlock*/, int numChannels)
    {
        fs = sampleRate; channels = std::clamp (numChannels, 1, 2);
        n = firLength (fs);
        kernelFft.prepare (n);
        zTable.resize ((size_t) (n / 2 + 1));
        for (int k = 0; k <= n / 2; ++k) zTable[(size_t) k] = std::polar (1.0, -twoPi * k / n);
        partition = n / partitionsPerFir;
        redesignEvery = std::max (1, (int) std::lround (0.02 * fs / partition));
        for (auto& c : conv) c.prepare (n, partition);
        for (auto& f : fifoIn) f.assign ((size_t) partition, 0.0);
        for (auto& f : fifoOut) f.assign ((size_t) partition, 0.0);
        blockIn.assign ((size_t) partition, 0.0); blockOut.assign ((size_t) partition, 0.0);
        smoothK = 1.0 - std::exp (-chunk / (0.02 * fs));
        reset();
    }

    void reset()
    {
        for (auto& c : conv) c.reset();
        for (auto& f : fifoIn) std::fill (f.begin(), f.end(), 0.0);
        for (auto& f : fifoOut) std::fill (f.begin(), f.end(), 0.0);
        for (auto& p : iirState) for (auto& b : p) for (auto& s : b) s = {};
        fifoPos = 0; chunkPos = 0; partCount = 0; designed = false;
    }

    void setParams (const Params& p) { target = p; }
    void snapParams (const Params& p) { target = cur = p; outGain = dbToGain (p.outputDb); designed = false; activeMode = p.mode; }

    int latency() const noexcept { return target.mode == Mode::Minimum ? 0 : n / 2 + partition; }
    int maxLatency() const noexcept { return n / 2 + partition; }
    int partitionSize() const noexcept { return partition; }
    int firTaps() const noexcept { return n; }
    const Params& current() const noexcept { return cur; }
    Meters meters;

    void process (float* const* ch, int numSamples)
    {
        ScopedNoDenormals nd;
        if (target.mode != activeMode) { activeMode = target.mode; reset(); }
        float pkIn = 0.0f, pkOut = 0.0f;
        for (int i = 0; i < numSamples; ++i)
        {
            if (chunkPos == 0) advanceChunk();
            chunkPos = (chunkPos + 1) % chunk;

            const double l = ch[0][i], r = channels > 1 ? ch[1][i] : l;
            double m = channels > 1 ? 0.5 * (l + r) : l, s = channels > 1 ? 0.5 * (l - r) : 0.0;
            if (activeMode == Mode::Minimum)
            {
                m = runIir (0, m);
                if (channels > 1) s = runIir (1, s);
            }
            else
            {
                fifoIn[0][(size_t) fifoPos] = m; fifoIn[1][(size_t) fifoPos] = s;
                m = fifoOut[0][(size_t) fifoPos]; s = fifoOut[1][(size_t) fifoPos];
                if (++fifoPos == partition)
                {
                    fifoPos = 0;
                    ++partCount;
                    for (int c = 0; c < channels; ++c)
                    {
                        conv[(size_t) c].process (fifoIn[(size_t) c].data(), blockOut.data());
                        std::copy (blockOut.begin(), blockOut.end(), fifoOut[(size_t) c].begin());
                    }
                }
            }
            const double ol = (m + s) * outGain, orr = (m - s) * outGain;
            pkIn = std::max ({ pkIn, (float) std::abs (l), (float) std::abs (r) });
            ch[0][i] = (float) ol;
            pkOut = std::max (pkOut, (float) std::abs (ol));
            if (channels > 1) { ch[1][i] = (float) orr; pkOut = std::max (pkOut, (float) std::abs (orr)); }
        }
        meters.inPeakDb.store ((float) gainToDb (std::max (pkIn, 1.0e-6f)), std::memory_order_relaxed);
        meters.outPeakDb.store ((float) gainToDb (std::max (pkOut, 1.0e-6f)), std::memory_order_relaxed);
    }

private:
    using State = std::array<double, 2>;

    double runIir (int path, double x)
    {
        for (int b = 0; b < numBands; ++b)
        {
            const auto& s = iirSecs[(size_t) path][(size_t) b];
            for (int k = 0; k < s.count; ++k)
            {
                const auto& c = s.c[(size_t) k];
                auto& z = iirState[(size_t) path][(size_t) b][(size_t) k];
                const double y = c.b0 * x + z[0];
                z[0] = c.b1 * x - c.a1 * y + z[1];
                z[1] = c.b2 * x - c.a2 * y;
                x = y;
            }
        }
        return x;
    }

    static double approach (double c, double t, double k, bool logDomain, bool& moved)
    {
        if (exactlyEqual (c, t)) return c;
        const double nx = logDomain ? c * std::pow (t / c, k) : c + (t - c) * k;
        if (std::abs (nx - t) <= (logDomain ? 1.0e-4 * t : 1.0e-4)) { moved = true; return t; }
        moved = true;
        return nx;
    }

    /** Every 32 samples: smooth continuous values, redesign what changed. FIR kernels are
        redesigned at most once per partition (at partition starts). */
    void advanceChunk()
    {
        bool moved = false, discrete = false;
        for (int b = 0; b < numBands; ++b)
        {
            auto& c = cur.bands[(size_t) b];
            const auto& t = target.bands[(size_t) b];
            if (c.on != t.on || c.type != t.type || c.slope != t.slope || c.route != t.route)
            {
                const bool typeChange = c.type != t.type || c.slope != t.slope;
                c.on = t.on; c.type = t.type; c.slope = t.slope; c.route = t.route; discrete = true;
                if (typeChange) for (auto& p : iirState) for (auto& s : p[(size_t) b]) s = {};
            }
            c.freq = approach (c.freq, t.freq, smoothK, true, moved);
            c.q = approach (c.q, t.q, smoothK, true, moved);
            c.gainDb = approach (c.gainDb, t.gainDb, smoothK, false, moved);
        }
        cur.blend = approach (cur.blend, target.blend, smoothK, false, moved);
        cur.outputDb = approach (cur.outputDb, target.outputDb, smoothK, false, moved);
        cur.mode = target.mode;
        outGain = dbToGain (cur.outputDb);
        if (moved || discrete) dirty = true;
        if (! designed) dirty = true;

        if (activeMode == Mode::Minimum)
        {
            if (dirty)
            {
                for (int path = 0; path < 2; ++path)
                    for (int b = 0; b < numBands; ++b)
                    {
                        auto& s = iirSecs[(size_t) path][(size_t) b];
                        if (cur.bands[(size_t) b].on && bandOnPath (cur.bands[(size_t) b], path)) designBand (cur.bands[(size_t) b], fs, s);
                        else s.count = 0;
                    }
                dirty = false; designed = true;
            }
        }
        else if (dirty && fifoPos == 0 && (! designed || partCount >= redesignEvery))
        {
            const double blend = activeMode == Mode::Linear ? 0.0 : std::clamp (cur.blend, 0.0, 1.0);
            bool split = false;   // only Stereo bands: Mid and Side share one kernel (designed once)
            for (const auto& b : cur.bands) split = split || (b.on && b.route != Route::Stereo);
            for (int path = 0; path < channels; ++path)
            {
                if (path == 0 || split) designKernel (cur, fs, path, n, blend, kernel, kernelWork, kernelFft, &zTable);
                conv[(size_t) path].load (kernel, ! designed);
            }
            dirty = false; designed = true; partCount = 0;
        }
    }

    double fs = 48000.0, smoothK = 0.1, outGain = 1.0;
    int channels = 2, n = 4096, partition = 256, redesignEvery = 4, partCount = 0, fifoPos = 0, chunkPos = 0;
    bool designed = false, dirty = true;
    Mode activeMode = Mode::Minimum;
    Params target, cur;
    std::array<std::array<Sections, numBands>, 2> iirSecs {};
    std::array<std::array<std::array<State, maxSections>, numBands>, 2> iirState {};
    std::array<PartitionedConvolver, 2> conv;
    std::array<std::vector<double>, 2> fifoIn, fifoOut;
    std::vector<double> blockIn, blockOut, kernel;
    std::vector<std::complex<double>> kernelWork, zTable;
    Fft kernelFft;
};
} // namespace xaza::phq
