// XazaDSP Core unit tests (Catch2 v3). Every tolerance below is a pass criterion recorded in TEST_REPORT.md.
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <xazadsp/XazaDSP.h>
#include <limits>
#include <random>

using namespace xaza::dsp;
using Catch::Matchers::WithinAbs;

namespace
{
std::vector<float> sine (double f, double fs, int n, double amp = 1.0, double phase = 0.0)
{
    std::vector<float> x ((size_t) n);
    for (int i = 0; i < n; ++i) x[(size_t) i] = (float) (amp * std::sin (twoPi * f * i / fs + phase));
    return x;
}

/** Least-squares amplitude of the component at f over x[start..end). */
double amplitudeAt (const std::vector<float>& x, double f, double fs, int start, int end)
{
    double ss = 0, cc = 0, sc = 0, xs = 0, xc = 0;
    for (int i = start; i < end; ++i)
    {
        const double s = std::sin (twoPi * f * i / fs), c = std::cos (twoPi * f * i / fs);
        ss += s * s; cc += c * c; sc += s * c; xs += x[(size_t) i] * s; xc += x[(size_t) i] * c;
    }
    const double det = ss * cc - sc * sc;
    const double a = (xs * cc - xc * sc) / det, b = (xc * ss - xs * sc) / det;
    return std::sqrt (a * a + b * b);
}

std::vector<float> stereoTone (double dbfs, double seconds, double fs)
{
    return sine (1000.0, fs, (int) std::lround (seconds * fs), dbToGain (dbfs));
}

double integratedOf (const std::vector<std::pair<double, double>>& parts, double fs)   // (dBFS, seconds), stereo 1 kHz
{
    LoudnessMeter m;
    m.prepare (fs, 2);
    long long t = 0;
    for (auto [db, sec] : parts)
    {
        const auto n = (long long) std::lround (sec * fs);
        const double a = dbToGain (db);
        for (long long i = 0; i < n; ++i, ++t)
        {
            const float v = (float) (a * std::sin (twoPi * 1000.0 * (double) t / fs));
            const float fr[2] = { v, v };
            m.processFrame (fr);
        }
    }
    return m.getIntegrated();
}
} // namespace

TEST_CASE ("Biquad designs hit their analytic targets", "[biquad]")
{
    const double fs = 48000.0;
    CHECK_THAT (designBiquad (FilterType::Bell, fs, 1000, 1.0, 6.0).magnitudeDb (1000, fs), WithinAbs (6.0, 1e-9));
    CHECK_THAT (designBiquad (FilterType::Bell, fs, 1000, 1.0, -12.0).magnitudeDb (1000, fs), WithinAbs (-12.0, 1e-9));
    CHECK_THAT (designBiquad (FilterType::LowShelf, fs, 200, 0.7071, 6.0).magnitudeDb (5, fs), WithinAbs (6.0, 0.01));
    CHECK_THAT (designBiquad (FilterType::HighShelf, fs, 5000, 0.7071, -4.0).magnitudeDb (23900, fs), WithinAbs (-4.0, 0.01));
    CHECK_THAT (designBiquad (FilterType::LowPass, fs, 1000).magnitudeDb (1000, fs), WithinAbs (-3.0103, 0.001));
    CHECK_THAT (designBiquad (FilterType::HighPass, fs, 1000).magnitudeDb (1000, fs), WithinAbs (-3.0103, 0.001));
    CHECK (designBiquad (FilterType::Notch, fs, 1000, 5.0).magnitudeDb (1000, fs) < -150.0);
    for (double f : { 20.0, 1000.0, 15000.0 })
        CHECK_THAT (designBiquad (FilterType::AllPass, fs, 1000).magnitudeDb (f, fs), WithinAbs (0.0, 1e-9));
    const auto tilt = designBiquad (FilterType::Tilt1, fs, 1000, 0.7, 6.0);
    CHECK_THAT (tilt.magnitudeDb (1000, fs), WithinAbs (0.0, 1e-9));
    CHECK_THAT (tilt.magnitudeDb (2, fs), WithinAbs (-3.0, 0.01));
    CHECK_THAT (tilt.magnitudeDb (23999, fs), WithinAbs (3.0, 0.01));
    for (auto t : { FilterType::LowPass, FilterType::HighPass, FilterType::Bell, FilterType::LowShelf, FilterType::HighShelf, FilterType::BandPass })
        for (double f : { 10.0, 100.0, 10000.0, 23000.0 })
            CHECK (designBiquad (t, fs, f, 0.3, 12.0).isStable());
}

TEST_CASE ("Biquad processing matches its frequency response", "[biquad]")
{
    for (double fs : { 44100.0, 96000.0, 192000.0 })
    {
        const auto k = designBiquad (FilterType::Bell, fs, 3000, 2.0, 9.0);
        for (double f : { 100.0, 3000.0, 12000.0 })
        {
            Biquad b; b.setCoeffs (k);
            auto x = sine (f, fs, (int) fs / 2);
            b.process (x.data(), (int) x.size());
            CHECK_THAT (gainToDb (amplitudeAt (x, f, fs, (int) fs / 4, (int) fs / 2)), WithinAbs (k.magnitudeDb (f, fs), 0.001));
        }
    }
}

TEST_CASE ("FFT equals the direct DFT and inverts exactly", "[fft]")
{
    const int n = 64;
    std::mt19937 rng (1);
    std::normal_distribution<double> g;
    std::vector<std::complex<double>> x ((size_t) n), X;
    for (auto& v : x) v = { g (rng), g (rng) };
    X = x;
    Fft fft (n);
    fft.forward (X.data());
    double err = 0;
    for (int k = 0; k < n; ++k)
    {
        std::complex<double> acc = 0;
        for (int i = 0; i < n; ++i) acc += x[(size_t) i] * std::polar (1.0, -twoPi * k * i / n);
        err = std::max (err, std::abs (acc - X[(size_t) k]));
    }
    CHECK (err < 1e-10);
    fft.inverse (X.data());
    double rt = 0;
    for (int i = 0; i < n; ++i) rt = std::max (rt, std::abs (X[(size_t) i] - x[(size_t) i]));
    CHECK (rt < 1e-13);

    std::vector<double> r ((size_t) n), back ((size_t) n);
    for (auto& v : r) v = g (rng);
    std::vector<std::complex<double>> bins ((size_t) (n / 2 + 1));
    fft.forwardReal (r.data(), bins.data());
    fft.inverseReal (bins.data(), back.data());
    for (int i = 0; i < n; ++i) CHECK_THAT (back[(size_t) i], WithinAbs (r[(size_t) i], 1e-12));
}

TEST_CASE ("STFT identity reconstructs the input delayed by fftSize", "[stft]")
{
    for (int hopDiv : { 2, 4, 8 })
    {
        Stft s;
        s.prepare (1024, 1024 / hopDiv);
        std::mt19937 rng (2);
        std::uniform_real_distribution<float> u (-1, 1);
        std::vector<float> x (20000), y (20000);
        for (auto& v : x) v = u (rng);
        // odd block sizes on purpose
        for (int pos = 0; pos < (int) x.size();)
        {
            const int n = std::min (333, (int) x.size() - pos);
            s.process (x.data() + pos, y.data() + pos, n, [] (std::complex<double>*, int) {});
            pos += n;
        }
        double err = 0;
        for (int i = 2 * 1024; i < (int) x.size(); ++i) err = std::max (err, (double) std::abs (y[(size_t) i] - x[(size_t) (i - s.latency())]));
        CHECK (err < 1e-6);
    }
}

TEST_CASE ("FIR design: linear and minimum phase", "[fir]")
{
    const double fs = 48000.0;
    const auto h = fir::lowpass (255, 0.5, window::kaiserBeta (100.0));
    CHECK_THAT (fir::magnitudeDb (h, 0.0, fs), WithinAbs (0.0, 1e-9));
    CHECK_THAT (fir::magnitudeDb (h, 5000.0, fs), WithinAbs (0.0, 0.001));
    CHECK (fir::magnitudeDb (h, 16000.0, fs) < -95.0);
    for (size_t i = 0; i < h.size(); ++i) CHECK_THAT (h[i], WithinAbs (h[h.size() - 1 - i], 1e-15));   // symmetric

    const auto m = fir::minimumPhase (h);
    for (double f : { 100.0, 3000.0, 9000.0 }) CHECK_THAT (fir::magnitudeDb (m, f, fs), WithinAbs (fir::magnitudeDb (h, f, fs), 0.01));
    double cH = 0, cM = 0, eH = 0, eM = 0;
    for (size_t i = 0; i < h.size(); ++i) { cH += i * h[i] * h[i]; eH += h[i] * h[i]; cM += i * m[i] * m[i]; eM += m[i] * m[i]; }
    CHECK (cM / eM < 0.25 * cH / eH);   // energy centroid much earlier

    FirFilter f; f.setKernel (h);
    std::vector<double> out;
    for (int i = 0; i < 300; ++i) out.push_back (f.process (i == 0 ? 1.0 : 0.0));
    for (size_t i = 0; i < h.size(); ++i) CHECK_THAT (out[i], WithinAbs (h[i], 1e-15));
}

TEST_CASE ("Oversampler: integer latency, flat passband, identity through ADAA(linear)", "[oversampling]")
{
    const double fs = 48000.0;
    for (int factor : { 1, 2, 4, 8, 16 })
    {
        Oversampler os;
        os.prepare (1, factor, 64, 512);
        std::vector<float> imp (512, 0.0f), out (512);
        imp[10] = 1.0f;
        os.upsample (0, imp.data(), 512);
        os.downsample (0, out.data(), 512);
        const auto peak = std::max_element (out.begin(), out.end(), [] (float a, float b) { return std::abs (a) < std::abs (b); }) - out.begin();
        CHECK (peak - 10 == os.getLatency());

        for (double f : { 1000.0, 10000.0, 18000.0 })
        {
            Adaa1 adaa; adaa.prepare (1, factor);
            Oversampler o2; o2.prepare (1, factor, 64, 4096, 1.0, 10.0, factor > 1 ? adaa.latency() : 0.0);
            Shaper lin { Curve::Linear };
            auto x = sine (f, fs, 16384, 0.5);
            std::vector<float> y (x.size());
            for (int pos = 0; pos < (int) x.size(); pos += 4096)
            {
                float* u = o2.upsample (0, x.data() + pos, 4096);
                if (factor > 1)
                    for (int i = 0; i < 4096 * factor; ++i)
                        u[i] = (float) adaa.process (0, u[i], [&] (double v) { return lin.f (v); }, [&] (double v) { return lin.F (v); });
                o2.downsample (0, y.data() + pos, 4096);
            }
            const double g = gainToDb (amplitudeAt (y, f, fs, 4096, 16384) / 0.5);
            INFO ("factor " << factor << " f " << f << " gain " << g);
            CHECK (std::abs (g) < (f > 15000.0 ? 0.05 : 0.01));
            // sample-exact alignment with the latency-delayed input
            const int L = o2.getLatency();
            double err = 0;
            for (int i = 4096; i < 16384; ++i) err = std::max (err, (double) std::abs (y[(size_t) i] - x[(size_t) (i - L)]));
            CHECK (gainToDb (err / 0.5) < (f > 15000.0 ? -30.0 : -50.0));
        }
    }
}

TEST_CASE ("Curves: F' == f, bounded, continuous", "[waveshaper]")
{
    for (auto c : { Curve::Hard, Curve::Knee, Curve::Cubic, Curve::Tanh, Curve::Sigmoid })
    {
        Shaper s { c, 0.3 };
        for (double x = -4.0; x <= 4.0; x += 0.0137)
        {
            const double h = 1e-6;
            CHECK_THAT ((s.F (x + h) - s.F (x - h)) / (2 * h), WithinAbs (s.f (x), 1e-5));
            CHECK (std::abs (s.f (x)) <= 1.0 + 1e-12);
            CHECK_THAT (s.F (x), WithinAbs (s.F (-x), 1e-12));
        }
        CHECK_THAT (s.F (0.0), WithinAbs (0.0, 1e-15));
        CHECK_THAT (s.f (0.01) / 0.01, WithinAbs (1.0, 1e-3));   // unity small-signal gain
    }
}

TEST_CASE ("ADAA lowers aliasing of a hard clipper", "[waveshaper][adaa]")
{
    const double fs = 48000.0, f0 = 1064.0 * 48000.0 / 8192.0;   // bin-centred tone (6234.375 Hz)
    const int n = 8192;
    Shaper s { Curve::Hard };
    Adaa1 adaa; adaa.prepare (1, 4);
    std::vector<double> naive ((size_t) n), anti ((size_t) n);
    for (int i = 0; i < n; ++i)
    {
        const double x = 4.0 * std::sin (twoPi * f0 * i / fs);
        naive[(size_t) i] = s.f (x);
        anti[(size_t) i] = adaa.process (0, x, [&] (double v) { return s.f (v); }, [&] (double v) { return s.F (v); });
    }
    auto aliasPower = [&] (const std::vector<double>& y)
    {
        Fft fft (n);
        std::vector<std::complex<double>> X ((size_t) n);
        const auto w = window::blackmanHarris (n);
        for (int i = 0; i < n; ++i) X[(size_t) i] = y[(size_t) i] * w[(size_t) i];
        fft.forward (X.data());
        const int k0 = 1064;   // fundamental bin
        double alias = 0, total = 0;
        for (int k = 1; k < n / 2; ++k)
        {
            const double p = std::norm (X[(size_t) k]);
            total += p;
            bool harmonic = false;
            for (int h = 1; h * k0 < n / 2 + 4; h += 2) if (std::abs (k - h * k0) <= 4) harmonic = true;
            if (! harmonic) alias += p;
        }
        return powerToDb (alias / total);
    };
    const double a = aliasPower (naive), b = aliasPower (anti);
    INFO ("alias naive " << a << " dB, ADAA " << b << " dB");
    CHECK (b < a - 6.0);   // base rate, drive x4, droop-corrected: measured -6.9 dB (see TEST_REPORT)
}

TEST_CASE ("Envelope, RMS, delay and moving minimum", "[dynamics]")
{
    const double fs = 48000.0;
    PeakEnvelope e; e.prepare (fs, 0.010, 0.100);
    double v = 0;
    for (int i = 0; i < 480; ++i) v = e.process (1.0);
    CHECK_THAT (v, WithinAbs (1.0 - std::exp (-1.0), 0.002));

    RmsDetector r; r.prepare (fs, 0.1);
    const auto x = sine (1000, fs, 48000, 0.8);
    double rv = 0;
    for (float s : x) rv = r.process (s);
    CHECK_THAT (rv, WithinAbs (0.8 / std::sqrt (2.0), 1e-4));

    DelayLine d; d.prepare (1, 100); d.setDelay (37);
    for (int i = 0; i < 200; ++i) { const float y = d.process (0, (float) i); if (i >= 37) CHECK (y == (float) (i - 37)); }

    MovingMin mm; mm.prepare (17);
    std::mt19937 rng (3); std::uniform_real_distribution<double> u (0, 1);
    std::vector<double> hist;
    for (int i = 0; i < 5000; ++i)
    {
        const double val = u (rng);
        hist.push_back (val);
        const double got = mm.process (val);
        double ref = 1e9;
        for (int k = std::max (0, i - 16); k <= i; ++k) ref = std::min (ref, hist[(size_t) k]);
        REQUIRE (got == ref);
    }
}

TEST_CASE ("Lookahead limiter never exceeds the ceiling at its detector", "[dynamics][limiter]")
{
    for (double fs : { 44100.0, 96000.0 })
    {
        LookaheadLimiter lim;
        lim.prepare (fs, 2, 0.002, 0.020);
        lim.setCeiling (dbToGain (-1.0));
        std::mt19937 rng (4);
        std::normal_distribution<double> g;
        const int L = lim.latency();
        std::vector<float> inL, outL;
        double worst = 0;
        for (int i = 0; i < (int) fs * 3; ++i)
        {
            const double burst = (i / 4000) % 3 == 0 ? 4.0 : 0.1;
            const float l = (float) (g (rng) * burst), r = (float) (g (rng) * burst * 0.5);
            const double gain = lim.computeGain (std::max (std::abs (l), std::abs (r)));
            const float yl = (float) (lim.delaySample (0, l) * gain), yr = (float) (lim.delaySample (1, r) * gain);
            inL.push_back (l); outL.push_back (yl);
            worst = std::max ({ worst, (double) std::abs (yl), (double) std::abs (yr) });
        }
        CHECK (worst <= dbToGain (-1.0) * (1.0 + 1e-6));
        // quiet parts recover to unity gain (release) and stay aligned
        CHECK_THAT (outL[(size_t) 11900] / inL[(size_t) (11900 - L)], WithinAbs (1.0, 0.03));
    }
}

TEST_CASE ("K-weighting matches the BS.1770 48 kHz coefficients", "[loudness]")
{
    BiquadCoeffs s, h;
    kWeightingCoeffs (48000.0, s, h);
    CHECK_THAT (s.b0, WithinAbs (1.53512485958697, 1e-8));
    CHECK_THAT (s.b1, WithinAbs (-2.69169618940638, 1e-8));
    CHECK_THAT (s.b2, WithinAbs (1.19839281085285, 1e-8));
    CHECK_THAT (s.a1, WithinAbs (-1.69065929318241, 1e-8));
    CHECK_THAT (s.a2, WithinAbs (0.73248077421585, 1e-8));
    CHECK_THAT (h.a1, WithinAbs (-1.99004745483398, 1e-8));
    CHECK_THAT (h.a2, WithinAbs (0.99007225036621, 1e-8));
}

TEST_CASE ("EBU Tech 3341 integrated loudness cases 1-5", "[loudness]")
{
    for (double fs : { 44100.0, 48000.0, 96000.0 })
    {
        INFO ("fs " << fs);
        CHECK_THAT (integratedOf ({ { -23.0, 20.0 } }, fs), WithinAbs (-23.0, 0.1));
        CHECK_THAT (integratedOf ({ { -33.0, 20.0 } }, fs), WithinAbs (-33.0, 0.1));
        CHECK_THAT (integratedOf ({ { -36.0, 10.0 }, { -23.0, 60.0 }, { -36.0, 10.0 } }, fs), WithinAbs (-23.0, 0.1));
        CHECK_THAT (integratedOf ({ { -72.0, 10.0 }, { -36.0, 10.0 }, { -23.0, 60.0 }, { -36.0, 10.0 }, { -72.0, 10.0 } }, fs), WithinAbs (-23.0, 0.1));
        CHECK_THAT (integratedOf ({ { -26.0, 20.1 }, { -20.0, 20.1 }, { -26.0, 20.1 } }, fs), WithinAbs (-23.0, 0.1));
    }
}

TEST_CASE ("EBU Tech 3342 loudness range cases 1-2, momentary / short-term", "[loudness]")
{
    const double fs = 48000.0;
    auto lra = [&] (double a, double b)
    {
        LoudnessMeter m; m.prepare (fs, 2);
        for (int part = 0; part < 2; ++part)
        {
            const auto x = stereoTone (part == 0 ? a : b, 20.0, fs);
            for (float v : x) { const float fr[2] = { v, v }; m.processFrame (fr); }
        }
        return m.getLoudnessRange();
    };
    CHECK_THAT (lra (-20.0, -30.0), WithinAbs (10.0, 1.0));
    CHECK_THAT (lra (-20.0, -15.0), WithinAbs (5.0, 1.0));

    LoudnessMeter m; m.prepare (fs, 2);
    for (float v : stereoTone (-20.0, 5.0, fs)) { const float fr[2] = { v, v }; m.processFrame (fr); }
    CHECK_THAT (m.getMomentary(), WithinAbs (-20.0, 0.05));
    CHECK_THAT (m.getShortTerm(), WithinAbs (-20.0, 0.05));
}

TEST_CASE ("True peak finds inter-sample peaks", "[truepeak]")
{
    for (double fs : { 44100.0, 48000.0, 96000.0 })
    {
        TruePeakDetector tp; tp.prepare (fs, 1);
        const auto x = sine (fs / 4.0, fs, 20000, 0.5, pi / 4.0);   // samples at +-0.354, true peak 0.5
        for (int i = 0; i < (int) x.size(); ++i) { if (i == 1000) tp.resetMax(); tp.process (0, x[(size_t) i]); }   // skip onset ringing
        INFO ("fs " << fs << " factor " << tp.getFactor() << " tp " << tp.getMaxTruePeakDb());
        CHECK_THAT (tp.getMaxTruePeakDb(), WithinAbs (gainToDb (0.5), 0.1));

        TruePeakDetector t2; t2.prepare (fs, 1);
        const auto y = sine (997.0, fs, 20000, 0.7);
        for (int i = 0; i < (int) y.size(); ++i) { if (i == 1000) t2.resetMax(); t2.process (0, y[(size_t) i]); }
        CHECK_THAT (t2.getMaxTruePeakDb(), WithinAbs (gainToDb (0.7), 0.02));
    }
}

TEST_CASE ("Correlation, crest factor, Mid/Side", "[stereo]")
{
    const double fs = 48000.0;
    CorrelationMeter c; c.prepare (fs);
    const auto a = sine (440, fs, 48000), b = sine (440, fs, 48000, 1.0, pi / 2);
    for (float v : a) c.process (v, v);
    CHECK_THAT (c.value(), WithinAbs (1.0, 1e-9));
    c.reset(); for (float v : a) c.process (v, -v);
    CHECK_THAT (c.value(), WithinAbs (-1.0, 1e-9));
    c.reset(); for (size_t i = 0; i < a.size(); ++i) c.process (a[i], b[i]);
    CHECK_THAT (c.value(), WithinAbs (0.0, 0.01));

    CrestFactorMeter cf;
    for (float v : a) cf.process (v);
    CHECK_THAT (cf.crestDb(), WithinAbs (3.0103, 0.01));

    float l = 0.3f, r = -0.7f;
    MidSide::encode (l, r); MidSide::decode (l, r);
    CHECK (l == 0.3f); CHECK (r == -0.7f);
}

TEST_CASE ("Linkwitz-Riley crossover sums flat (2 and 4 bands)", "[crossover]")
{
    const double fs = 48000.0;
    for (int bands : { 2, 4 })
    {
        MultibandSplitter sp;
        sp.prepare (fs, bands == 2 ? std::vector<double> { 1000.0 } : std::vector<double> { 120.0, 1000.0, 6000.0 });
        for (double f : { 50.0, 120.0, 700.0, 1000.0, 6000.0, 15000.0 })
        {
            sp.reset();
            const auto x = sine (f, fs, 48000);
            std::vector<float> y (x.size());
            double bandv[MultibandSplitter::maxBands];
            for (size_t i = 0; i < x.size(); ++i)
            {
                sp.process (x[i], bandv);
                double s = 0; for (int k = 0; k < sp.numBands(); ++k) s += bandv[k];
                y[i] = (float) s;
            }
            CHECK_THAT (gainToDb (amplitudeAt (y, f, fs, 24000, 48000)), WithinAbs (0.0, 0.001));
        }
    }
}

TEST_CASE ("Smoothing arrives exactly; transient and resonance detection; psychoacoustics; presets", "[misc]")
{
    LinearSmoother s; s.prepare (48000, 0.01, 0.0);
    s.setTarget (1.0);
    double v = 0; for (int i = 0; i < 480; ++i) v = s.next();
    CHECK (v == 1.0); CHECK_FALSE (s.isSmoothing());

    TransientDetector td; td.prepare (48000);
    double steady = 0, hit = 0;
    const auto x = sine (200, 48000, 48000, 0.2);
    for (int i = 0; i < 48000; ++i) { const double t = td.process (x[(size_t) i]); if (i > 40000) steady = std::max (steady, t); }
    for (int i = 0; i < 2000; ++i) hit = std::max (hit, td.process (i < 200 ? (i % 2 ? 0.9 : -0.9) : 0.0));
    CHECK (steady < 1.0); CHECK (hit > 6.0);

    const int N = 4096;
    std::vector<double> mag ((size_t) (N / 2 + 1), -60.0), scratch (mag.size());
    mag[400] = -30.0; mag[399] = -40.0; mag[401] = -40.0;
    Resonance res[8];
    const int found = detectResonances (mag.data(), (int) mag.size(), 48000, N, 1.0 / 3.0, 6.0, 20, 20000, res, 8, scratch.data());
    REQUIRE (found == 1);
    CHECK_THAT (res[0].freq, WithinAbs (400 * 48000.0 / N, 1.0));

    CHECK_THAT (psycho::hzToBark (1000), WithinAbs (8.5, 0.1));
    CHECK (psycho::thresholdInQuietDb (3500) < 0.0);
    CHECK (psycho::thresholdInQuietDb (50) > 30.0);
    CHECK_THAT (psycho::erbBandwidth (1000), WithinAbs (132.6, 0.1));

    Preset p { "Test", 1, { { "drive", 6.5 }, { "ceiling", -0.3 } } }, q;
    REQUIRE (Preset::parse (p.serialize(), q));
    CHECK (q.name == "Test"); CHECK (q.values["drive"] == 6.5); CHECK (q.values["ceiling"] == -0.3);
    CHECK_FALSE (Preset::parse ("garbage", q));
}

TEST_CASE ("No NaN / denormal blow-up after silence; sanitising", "[robustness]")
{
    ScopedNoDenormals nd;
    Biquad b; b.setCoeffs (designBiquad (FilterType::LowPass, 48000, 20.0, 0.7));
    double y = b.process (1.0);
    for (int i = 0; i < 48000 * 10; ++i) y = b.process (0.0);
    CHECK (std::isfinite (y));
    CHECK (std::abs (y) < 1e-20);
    float bad[4] = { 1.0f, std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity(), -2.0f };
    CHECK (sanitize (bad, 4));
    CHECK (allFinite (bad, 4));
}

TEST_CASE ("matched filters: analog fit, stability, high-pass double zero")
{
    using namespace xaza::dsp;
    auto maxErr = [] (const BiquadCoeffs& c, const analog::Prototype& p, double fs, double fc)
    {
        double e = 0.0;
        for (double f = 20.0; f < std::min (20000.0, 0.499 * fs); f *= 1.02)
            e = std::max (e, std::abs (c.magnitudeDb (f, fs) - p.magnitudeDb (f / fc)));
        return e;
    };
    const double fs = 48000.0;
    BiquadCoeffs c;
    // boosted bell near Nyquist: matched within 1.0 dB where the bilinear design is off by ~6 dB
    REQUIRE (designMatched (analog::bell (12.0, 1.0), fs, 16000.0, c));
    CHECK (c.isStable());
    CHECK (maxErr (c, analog::bell (12.0, 1.0), fs, 16000.0) < 1.0);
    CHECK (maxErr (designBiquad (FilterType::Bell, fs, 16000.0, 1.0, 12.0), analog::bell (12.0, 1.0), fs, 16000.0) > 5.0);
    // shelves are essentially exact at low corner frequencies
    REQUIRE (designMatched (analog::lowShelf (6.0, 0.7071), fs, 100.0, c));
    CHECK (maxErr (c, analog::lowShelf (6.0, 0.7071), fs, 100.0) < 0.001);
    // high-pass keeps a double zero at DC (12 dB/oct) and unity far above the corner
    REQUIRE (designMatched (analog::highPass2 (0.7071), fs, 1000.0, c));
    CHECK (std::abs (c.b0 + c.b1 + c.b2) < 1.0e-12);
    CHECK (std::abs (c.b1 + 2.0 * c.b0) < 1.0e-12);
    CHECK (std::abs (c.magnitudeDb (12000.0, fs)) < 0.05);
    // first-order low-pass matched at DC and Nyquist
    REQUIRE (designMatched (analog::lowPass1(), fs, 5000.0, c));
    CHECK (std::abs (c.magnitudeDb (1.0, fs)) < 1.0e-6);
    CHECK (std::abs (c.magnitudeDb (0.5 * fs - 1.0e-6, fs) - analog::lowPass1().magnitudeDb (0.5 * fs / 5000.0)) < 1.0e-3);
}
