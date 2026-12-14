#pragma once

namespace xalza
{
/** Multi-band mastering EQ engine shared by the XAZA EQs.
    - Shapes: bell, low/high shelf, low/high cut (6..48 dB/oct), notch, band pass, tilt
    - Routing per band: stereo, mid, side, left, right
    - Phase modes:
        zeroLatency  minimum-phase biquads at the host rate
        natural      biquads designed and run at 4x (no cramping near Nyquist), min-phase IIR resampling
        linear       linear-phase FIR (analog-matched magnitude), two stages: L/R then M/S
    The magnitude used for the display and for the linear-phase design is the same function. */
class EqEngine
{
public:
    enum Shape { bell, lowShelf, highShelf, lowCut, highCut, notch, bandPass, tilt, numShapes };
    enum Route { stereo, mid, side, left, right, numRoutes };
    enum Phase { zeroLatency, natural, linear };
    static constexpr int maxBands = 8, maxSections = 4;

    struct Band
    {
        bool on = false;
        int shape = bell, slope = 1, route = stereo;   // slope: 0..4 = 6, 12, 24, 36, 48 dB/oct
        float hz = 1000.0f, gainDb = 0.0f, q = 0.71f;
        bool operator== (const Band& o) const noexcept
        {
            return on == o.on && shape == o.shape && slope == o.slope && route == o.route
                && hz == o.hz && gainDb == o.gainDb && q == o.q;
        }
    };
    using Bands = std::array<Band, maxBands>;

    static juce::StringArray shapeNames()  { return { "Bell", "Low shelf", "High shelf", "Low cut", "High cut", "Notch", "Band pass", "Tilt" }; }
    static juce::StringArray slopeNames()  { return { "6 dB", "12 dB", "24 dB", "36 dB", "48 dB" }; }
    static juce::StringArray routeNames()  { return { "Stereo", "Mid", "Side", "Left", "Right" }; }
    static juce::StringArray phaseNames()  { return { "Zero latency", "Natural", "Linear phase" }; }

    /** Biquad sections of one band designed at rate fs. Returns the number of sections. */
    static int design (const Band& b, double fs, std::array<BiquadCoeffs, maxSections>& out)
    {
        using C = BiquadCoeffs;
        const double hz = juce::jlimit (10.0, fs * 0.49, (double) b.hz), q = b.q, g = b.gainDb;
        switch (b.shape)
        {
            case bell:      out[0] = C::make (C::peak, fs, hz, q, g); return 1;
            case lowShelf:  out[0] = C::make (C::lowShelf, fs, hz, q, g); return 1;
            case highShelf: out[0] = C::make (C::highShelf, fs, hz, q, g); return 1;
            case notch:     out[0] = C::make (C::notch, fs, hz, q, 0); return 1;
            case bandPass:  out[0] = C::make (C::bandPass, fs, hz, q, 0); return 1;
            case tilt:      out[0] = C::make (C::lowShelf, fs, hz, 0.5, -g * 0.5); out[1] = C::make (C::highShelf, fs, hz, 0.5, g * 0.5); return 2;
            case lowCut:
            case highCut:
            {
                const bool hp = b.shape == lowCut;
                if (b.slope == 0) { out[0] = firstOrder (hp, fs, hz); return 1; }
                if (b.slope == 1) { out[0] = C::make (hp ? C::highPass : C::lowPass, fs, hz, q, 0); return 1; }
                // Butterworth cascades
                static const double q2[] = { 0.5412, 1.3066 }, q3[] = { 0.5176, 0.7071, 1.9319 }, q4[] = { 0.5098, 0.6013, 0.9000, 2.5629 };
                const double* qs = b.slope == 2 ? q2 : b.slope == 3 ? q3 : q4;
                const int n = b.slope == 2 ? 2 : b.slope == 3 ? 3 : 4;
                for (int i = 0; i < n; ++i) out[(size_t) i] = C::make (hp ? C::highPass : C::lowPass, fs, hz, qs[i], 0);
                return n;
            }
            default: break;
        }
        return 0;
    }

    static BiquadCoeffs firstOrder (bool highPass, double fs, double hz)
    {
        const auto k = std::tan (juce::MathConstants<double>::pi * hz / fs);
        BiquadCoeffs c;
        c.a1 = (k - 1.0) / (k + 1.0);
        c.a2 = 0.0; c.b2 = 0.0;
        if (highPass) { c.b0 = 1.0 / (k + 1.0); c.b1 = -c.b0; }
        else          { c.b0 = k / (k + 1.0);   c.b1 = c.b0; }
        return c;
    }

    /** Magnitude of one band (dB). analog = designed at a high rate (what natural/linear modes deliver). */
    static double bandDb (const Band& b, double hz, double fs, bool analog)
    {
        if (! b.on) return 0.0;
        const double designFs = analog ? juce::jmax (fs * 4.0, 192000.0) : fs;
        std::array<BiquadCoeffs, maxSections> sec;
        const int n = design (b, designFs, sec);
        double db = 0;
        for (int i = 0; i < n; ++i) db += sec[(size_t) i].magnitudeDb (hz, designFs);
        return db;
    }

    /** Total magnitude for the bands of the given routes (any route when routeMask = 0xff). */
    static double totalDb (const Bands& bands, double hz, double fs, bool analog, int routeMask = 0xff)
    {
        double db = 0;
        for (auto& b : bands)
            if ((routeMask >> b.route) & 1) db += bandDb (b, hz, fs, analog);
        return db;
    }

    /** Loudness change of an EQ setting on typical programme: power gain averaged over a pink
        spectrum (equal weight per octave), K-weighted (BS.1770), mid/left/right routes counted
        and side routes ignored (the side carries little of the loudness). Returns dB. */
    static double loudnessChangeDb (const Bands& bands, double fs, bool analog)
    {
        static constexpr int points = 48;
        const auto shelf = BiquadCoeffs::make (BiquadCoeffs::highShelf, 48000.0, 1681.97, 0.7072, 4.0);
        const auto hp = BiquadCoeffs::make (BiquadCoeffs::highPass, 48000.0, 38.13, 0.5003, 0.0);
        const int maskL = (1 << stereo) | (1 << mid) | (1 << left), maskR = (1 << stereo) | (1 << mid) | (1 << right);
        double num = 0.0, den = 0.0;
        for (int i = 0; i < points; ++i)
        {
            const double hz = 20.0 * std::pow (1000.0, (i + 0.5) / points);
            if (hz >= 0.49 * fs) break;
            const double w = std::pow (10.0, (shelf.magnitudeDb (hz, 48000.0) + hp.magnitudeDb (hz, 48000.0)) / 10.0);
            const double gL = std::pow (10.0, totalDb (bands, hz, fs, analog, maskL) / 10.0);
            const double gR = std::pow (10.0, totalDb (bands, hz, fs, analog, maskR) / 10.0);
            num += w * 0.5 * (gL + gR);
            den += w;
        }
        return den > 0.0 ? 10.0 * std::log10 (num / den) : 0.0;
    }

    // ---------------------------------------------------------------------------------------------
    EqEngine() : irThread (*this) {}
    ~EqEngine() { irThread.stopThread (2000); }

    void prepare (double sampleRate, int maxBlock, int numChannels)
    {
        irThread.stopThread (2000);   // no kernel build in flight while the sizes change
        fs = sampleRate;
        channels = juce::jlimit (1, 2, numChannels);
        for (auto& band : filters) for (auto& f : band) f.reset();
        for (auto& band : filtersOs) for (auto& f : band) f.reset();
        os = std::make_unique<juce::dsp::Oversampling<float>> ((size_t) channels, 2,
                 juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, false, true);
        os->initProcessing ((size_t) maxBlock);
        firSize = sampleRate <= 50000.0 ? 4096 : sampleRate <= 100000.0 ? 8192 : 16384;
        const juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) maxBlock, (juce::uint32) 2 };
        convLR.prepare (spec);
        convMS.prepare (spec);
        stereoScratch.setSize (2, maxBlock);
        designed = {};
        lastDesigned = {};
        haveIr = false;
        irReady = false;
        irThread.startThread();
        requestIr (current);
    }

    void setPhase (int p) noexcept { phase = p; }
    int getLatencySamples() const noexcept
    {
        if (phase == natural && os != nullptr) return (int) std::round (os->getLatencyInSamples());
        if (phase == linear) return firSize;   // two linear-phase stages of firSize/2 each
        return 0;
    }

    /** Audio thread. */
    void process (juce::AudioBuffer<float>& buffer, const Bands& bands) noexcept
    {
        const int ch = juce::jmin (buffer.getNumChannels(), channels);
        juce::dsp::AudioBlock<float> block (buffer);
        auto sub = block.getSubsetChannelBlock (0, (size_t) ch);
        if (phase == linear)
        {
            if (! (bands == current)) { current = bands; requestIr (bands); }
            if (irReady.load (std::memory_order_acquire))   // new kernels from the worker (moved, no allocation)
            {
                using C = juce::dsp::Convolution;
                convLR.loadImpulseResponse (std::move (readyLR), fs, C::Stereo::yes, C::Trim::no, C::Normalise::no);
                convMS.loadImpulseResponse (std::move (readyMS), fs, C::Stereo::yes, C::Trim::no, C::Normalise::no);
                irReady.store (false, std::memory_order_release);
            }
            processLinear (buffer, ch);
            return;
        }
        if (phase == natural)
        {
            auto up = os->processSamplesUp (sub);
            runIir (up, bands, fs * 4.0, filtersOs, designedOs);
            os->processSamplesDown (sub);
            return;
        }
        runIir (sub, bands, fs, filters, designed);
    }

private:
    using FilterBank = std::array<std::array<Biquad, maxSections>, maxBands>;
    using DesignCache = std::array<Band, maxBands>;

    void runIir (juce::dsp::AudioBlock<float>& block, const Bands& bands, double rate, FilterBank& bank, DesignCache& cache) noexcept
    {
        const int ch = (int) block.getNumChannels(), n = (int) block.getNumSamples();
        for (int bi = 0; bi < maxBands; ++bi)
        {
            const auto& b = bands[(size_t) bi];
            if (! b.on) continue;
            auto& sections = bank[(size_t) bi];
            std::array<BiquadCoeffs, maxSections> sec;
            const int ns = design (b, rate, sec);
            // a changed band ramps its coefficients per sample across this sub-block (the stability
            // region of (a1, a2) is convex, so every interpolated section is stable): no zipper steps
            std::array<BiquadCoeffs, maxSections> from;
            const bool ramp = ! (cache[(size_t) bi] == b) && cache[(size_t) bi].on && cache[(size_t) bi].shape == b.shape
                              && cache[(size_t) bi].slope == b.slope && cache[(size_t) bi].route == b.route;
            if (! (cache[(size_t) bi] == b))
            {
                for (int s = 0; s < ns; ++s) { from[(size_t) s] = sections[(size_t) s].coeffs(); sections[(size_t) s].setCoeffs (sec[(size_t) s]); }
                cache[(size_t) bi] = b;
            }
            const bool msRoute = (b.route == mid || b.route == side) && ch > 1;
            if (msRoute) midside::encode (block);
            for (int c = 0; c < ch; ++c)
            {
                const bool use = b.route == stereo || (ch == 1)
                              || (msRoute && ((b.route == mid && c == 0) || (b.route == side && c == 1)))
                              || (b.route == left && c == 0) || (b.route == right && c == 1);
                if (! use) continue;
                auto* d = block.getChannelPointer ((size_t) c);
                for (int s = 0; s < ns; ++s)
                {
                    auto& f = sections[(size_t) s];
                    if (ramp)
                    {
                        const auto a = from[(size_t) s], z = sec[(size_t) s];
                        for (int i = 0; i < n; ++i)
                        {
                            const double t = (double) (i + 1) / n;
                            f.setCoeffs ({ a.b0 + (z.b0 - a.b0) * t, a.b1 + (z.b1 - a.b1) * t, a.b2 + (z.b2 - a.b2) * t,
                                           a.a1 + (z.a1 - a.a1) * t, a.a2 + (z.a2 - a.a2) * t });
                            d[i] = f.process (c, d[i]);
                        }
                    }
                    else
                        for (int i = 0; i < n; ++i) d[i] = f.process (c, d[i]);
                }
            }
            if (msRoute) midside::decode (block);
        }
    }

    void processLinear (juce::AudioBuffer<float>& buffer, int ch) noexcept
    {
        const int n = buffer.getNumSamples();
        // the convolvers always run in stereo: mono input is duplicated, keeping latency constant
        for (int c = 0; c < 2; ++c) stereoScratch.copyFrom (c, 0, buffer, juce::jmin (c, ch - 1), 0, n);
        juce::dsp::AudioBlock<float> blk (stereoScratch);
        auto sub = blk.getSubBlock (0, (size_t) n);
        convLR.process (juce::dsp::ProcessContextReplacing<float> (sub));
        midside::encode (sub);
        convMS.process (juce::dsp::ProcessContextReplacing<float> (sub));
        midside::decode (sub);
        for (int c = 0; c < ch; ++c) buffer.copyFrom (c, 0, stereoScratch, c, 0, n);
    }

    void requestIr (const Bands& bands)
    {
        {
            const juce::SpinLock::ScopedTryLockType lock (pendingLock);
            if (! lock.isLocked()) return;   // try again next block
            pending = bands;
        }
        irThread.notify();
    }

    /** Worker thread: frequency-sampled zero-phase kernels, shifted to firSize/2 and windowed. */
    void buildIr()
    {
        Bands bands;
        {
            const juce::SpinLock::ScopedLockType lock (pendingLock);
            bands = pending;
        }
        if (haveIr && bands == lastDesigned) return;
        const int N = firSize;
        const int order = juce::roundToInt (std::log2 ((double) N));
        juce::dsp::FFT fft (order);
        auto kernel = [&] (int routeMask)
        {
            std::vector<float> data ((size_t) N * 2, 0.0f);
            for (int k = 0; k <= N / 2; ++k)
            {
                const double hz = juce::jmax (1.0, k * fs / N);
                const auto mag = (float) std::pow (10.0, totalDb (bands, hz, fs, true, routeMask) / 20.0);
                data[(size_t) (2 * k)] = mag;   // zero phase
                if (k > 0 && k < N / 2) data[(size_t) (2 * (N - k))] = mag;
            }
            fft.performRealOnlyInverseTransform (data.data());
            std::vector<float> h ((size_t) N);
            for (int i = 0; i < N; ++i)
            {
                const auto src = (i + N / 2) % N;   // centre the impulse
                const auto w = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (float) N);
                h[(size_t) i] = data[(size_t) src] * w;
            }
            return h;
        };
        // L/R stage: stereo bands combined with the left / right bands; M/S stage: mid / side bands
        const auto kl = kernel ((1 << stereo) | (1 << left)), kr = kernel ((1 << stereo) | (1 << right));
        const auto m = kernel (1 << mid), s = kernel (1 << side);
        juce::AudioBuffer<float> lr (2, N), ms (2, N);
        for (int i = 0; i < N; ++i)
        {
            lr.setSample (0, i, kl[(size_t) i]); lr.setSample (1, i, kr[(size_t) i]);
            ms.setSample (0, i, m[(size_t) i]);  ms.setSample (1, i, s[(size_t) i]);
        }
        // handed to the audio thread: juce::dsp::Convolution's command queue accepts pushes from one
        // thread only, and process() pushes too, so loading from here would race with it
        while (irReady.load (std::memory_order_acquire) && ! irThread.threadShouldExit())
            juce::Thread::sleep (5);   // previous kernels not taken yet (audio stopped / not linear)
        readyLR = std::move (lr);
        readyMS = std::move (ms);
        irReady.store (true, std::memory_order_release);
        lastDesigned = bands;
        haveIr = true;
    }

    struct IrThread : juce::Thread
    {
        explicit IrThread (EqEngine& e) : juce::Thread ("XAZA EQ linear phase"), engine (e) {}
        void run() override
        {
            while (! threadShouldExit())
            {
                wait (-1);
                if (! threadShouldExit()) engine.buildIr();
            }
        }
        EqEngine& engine;
    };

    double fs = 48000.0;
    int channels = 2, phase = zeroLatency, firSize = 4096;
    FilterBank filters, filtersOs;
    DesignCache designed {}, designedOs {};
    std::unique_ptr<juce::dsp::Oversampling<float>> os;
    juce::dsp::Convolution convLR, convMS;
    juce::AudioBuffer<float> stereoScratch;
    Bands current {}, pending {}, lastDesigned {};
    std::atomic<bool> haveIr { false }, irReady { false };
    juce::AudioBuffer<float> readyLR, readyMS;   // built by the worker, taken by process()
    juce::SpinLock pendingLock;
    IrThread irThread;
};
} // namespace xalza
