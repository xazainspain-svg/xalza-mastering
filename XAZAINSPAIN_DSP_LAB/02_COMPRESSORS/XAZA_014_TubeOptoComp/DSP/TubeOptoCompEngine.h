// XAZA TUBE OPTO COMP (catalogue 014) - DSP engine (framework independent, built on XazaDSP Core).
// XAZAINSPAIN AUDIO TECHNOLOGIES. Original design: a smooth optical-style mastering compressor with continuous controls,
// a program-dependent release memory and an adjustable output-stage colour; no circuit or cell is modelled and no other
// product's code or behaviour is copied.
//
// Detector: RMS (5 ms window) of the signal, optional 2nd-order sidechain high-pass in front. Link: max of the channels.
// Static curve: threshold, ratio 1.5 .. 10, fixed soft knee 10 dB (Core compressorGainDb).
// Gain smoothing in dB: attack time constant when the gain goes down; release time constant Release * (1 + 4 m).
//   Memory m (0 .. 1, per channel) charges towards 1 with a 2 s time constant while the target gain reduction (level above
//   the curve) exceeds 1 dB and
//   discharges towards 0 with 5 s otherwise: after a long compressed passage the release is up to five times slower.
// Colour: asymmetric tanh (k = 1.5, bias 0.15: mostly 2nd harmonic), 4x oversampled with first-order ADAA, unity small-
//   signal slope; the added distortion (wet - clean) passes a 5 Hz DC blocker and is scaled by Colour (0 .. 100 %).
//   Colour 0 adds nothing: the output is the clean path (delayed by the same 47-sample latency), bit for bit.
// Stereo: Link or M/S (Mid and Side compressed separately). Output gain, Mix against the delayed dry signal.
// Processing in chunks of 32 samples (block-size independent).
#pragma once
#include <xazadsp/XazaDSP.h>
#include <array>
#include <atomic>
#include <vector>

namespace xaza::tub
{
using namespace xaza::dsp;

enum class Stereo { Link = 0, MidSide = 1 };

inline constexpr double kneeDb = 10.0, rmsS = 0.005, memChargeS = 2.0, memDischargeS = 5.0, memGrDb = 1.0, memFactor = 4.0;
inline constexpr double dcBlockHz = 5.0, driveK = 1.5, asymBias = 0.15;
inline constexpr int osFactor = 4, osTaps = 48;

struct Params
{
    double thresholdDb = -20.0;    // -40 .. 0
    double ratio = 3.0;            // 1.5 .. 10
    double attackMs = 20.0;        // 0.5 .. 300
    double releaseMs = 300.0;      // 50 .. 5000
    double sidechainHpfHz = 0.0;   // 0 = off, else 20 .. 300
    double colour = 0.0;           // 0 .. 1
    Stereo stereo = Stereo::Link;
    double outputDb = 0.0;         // -12 .. +24
    double mix = 1.0;              // 0 .. 1
};

struct Meters
{
    std::atomic<float> inputPeakDb { -120.0f }, outputPeakDb { -120.0f }, gainReductionDb { 0.0f }, detectorDb { -120.0f }, memory { 0.0f };
};

inline double staticGainDb (double levelDb, const Params& p) noexcept { return compressorGainDb (levelDb, p.thresholdDb, std::clamp (p.ratio, 1.5, 10.0), kneeDb); }

/** Steady-state output level for a constant (DC) input level, Mix 100 %, sidechain filter off (colour adds no DC). */
inline double steadyOutputDb (double inDb, const Params& p) noexcept { return inDb + staticGainDb (inDb, p) + p.outputDb; }

class Engine
{
public:
    static constexpr int chunk = 32;

    void prepare (double sampleRate, int /*maximumBlock*/, int numChannels)
    {
        fs = sampleRate;
        channels = std::clamp (numChannels, 1, 2);
        adaa.prepare (channels, osFactor);
        os.prepare (channels, osFactor, osTaps, chunk, 0.95, 10.0, adaa.latency());
        cleanDelay.prepare (channels, os.getLatency()); cleanDelay.setDelay (os.getLatency());
        dryDelay.prepare (channels, os.getLatency());   dryDelay.setDelay (os.getLatency());
        smThr.prepare (fs, 0.02, p.thresholdDb);
        smOut.prepare (fs, 0.02, p.outputDb);
        smMix.prepare (fs, 0.02, p.mix);
        smCol.prepare (fs, 0.02, p.colour);
        dcR = std::exp (-twoPi * dcBlockHz / fs);
        aRms = timeConstantCoeff (rmsS, fs);
        aMc = timeConstantCoeff (memChargeS, fs); aMd = timeConstantCoeff (memDischargeS, fs);
        stereo = p.stereo;
        appliedHpf = -1.0;
        setParams (p);
        reset();
    }

    void reset()
    {
        os.reset(); adaa.reset(); cleanDelay.reset(); dryDelay.reset();
        for (auto& b : hpf) b.reset();
        power = {}; y = {}; mem = {}; dcX = {}; dcY = {}; colourWasOn = false;
    }

    int latency() const noexcept { return os.getLatency(); }

    void setParams (const Params& np) noexcept
    {
        p = np;
        smThr.setTarget (std::clamp (p.thresholdDb, -40.0, 0.0));
        smOut.setTargetDb (std::clamp (p.outputDb, -12.0, 24.0));
        smMix.setTarget (std::clamp (p.mix, 0.0, 1.0));
        smCol.setTarget (std::clamp (p.colour, 0.0, 1.0));
        ratio = std::clamp (p.ratio, 1.5, 10.0);
        aAtt = timeConstantCoeff (std::clamp (p.attackMs, 0.5, 300.0) * 0.001, fs);
        tRel = std::clamp (p.releaseMs, 50.0, 5000.0) * 0.001;
        if (p.stereo != stereo) { stereo = p.stereo; power = {}; y = {}; mem = {}; for (auto& b : hpf) b.reset(); }
        const double hz = p.sidechainHpfHz >= 20.0 ? std::min (p.sidechainHpfHz, 300.0) : 0.0;
        if (hz < appliedHpf || hz > appliedHpf)
        {
            if (hz > 0.0)
            {
                const auto k = designBiquad (FilterType::HighPass, fs, hz, 0.7071067811865476);
                for (auto& b : hpf) b.setCoeffs (k);
            }
            appliedHpf = hz;
        }
    }

    void snapParams (const Params& np) noexcept
    {
        setParams (np);
        smThr.snap (std::clamp (np.thresholdDb, -40.0, 0.0));
        smOut.snapDb (std::clamp (np.outputDb, -12.0, 24.0));
        smMix.snap (std::clamp (np.mix, 0.0, 1.0));
        smCol.snap (std::clamp (np.colour, 0.0, 1.0));
    }

    void process (float* const* ch, int n) noexcept
    {
        ScopedNoDenormals noDenormals;
        for (int c = 0; c < channels; ++c) sanitize (ch[c], n);
        inPeak = outPeak = 0.0; minGr = 0.0; detMax = -240.0;
        for (int start = 0; start < n; start += chunk)
        {
            float* sub[2] { ch[0] + start, channels > 1 ? ch[1] + start : nullptr };
            processChunk (sub, std::min (chunk, n - start));
        }
        meters.inputPeakDb.store ((float) gainToDb (inPeak, -120.0));
        meters.outputPeakDb.store ((float) gainToDb (outPeak, -120.0));
        meters.gainReductionDb.store ((float) std::max (-48.0, minGr));
        meters.detectorDb.store ((float) std::max (-120.0, detMax));
        meters.memory.store ((float) std::max (mem[0], mem[1]));
    }

    Meters meters;

private:
    void processChunk (float* const* ch, int n) noexcept
    {
        const bool ms = channels > 1 && stereo == Stereo::MidSide;

        // 1. compressor per sample
        for (int i = 0; i < n; ++i)
        {
            const double thr = smThr.next();
            std::array<double, 2> x { ch[0][i], channels > 1 ? (double) ch[1][i] : 0.0 }, v = x;
            for (int c = 0; c < channels; ++c) { inPeak = std::max (inPeak, std::abs (x[(size_t) c])); dry[(size_t) c][(size_t) i] = (float) x[(size_t) c]; }
            if (ms) v = { 0.5 * (x[0] + x[1]), 0.5 * (x[0] - x[1]) };
            std::array<double, 2> lev { -240.0, -240.0 };
            for (int c = 0; c < channels; ++c)
            {
                const double s = appliedHpf > 0.0 ? hpf[(size_t) c].process (v[(size_t) c]) : v[(size_t) c];
                auto& pw = power[(size_t) c];
                pw = s * s + aRms * (pw - s * s);
                lev[(size_t) c] = powerToDb (pw, -240.0);
            }
            if (! ms && channels > 1) lev[0] = lev[1] = std::max (lev[0], lev[1]);
            detMax = std::max ({ detMax, lev[0], channels > 1 ? lev[1] : -240.0 });
            std::array<double, 2> u {};
            for (int c = 0; c < channels; ++c)
            {
                const double G = compressorGainDb (lev[(size_t) c], thr, ratio, kneeDb);
                auto& g = y[(size_t) c];
                auto& m = mem[(size_t) c];
                m = G < -memGrDb ? 1.0 + aMc * (m - 1.0) : aMd * m;
                if (G < g) g = G + aAtt * (g - G);
                else g = G + std::exp (-1.0 / (tRel * (1.0 + memFactor * m) * fs)) * (g - G);
                minGr = std::min (minGr, g);
                u[(size_t) c] = v[(size_t) c] * dbToGain (g);
            }
            if (ms) u = { u[0] + u[1], u[0] - u[1] };
            for (int c = 0; c < channels; ++c) comp[(size_t) c][(size_t) i] = (float) u[(size_t) c];
        }

        // 2. colour path (4x, ADAA), only while Colour is above 0 or fading
        const bool colour = smCol.isSmoothing() || smCol.getCurrent() > 0.0;
        if (colour && ! colourWasOn) adaa.reset();
        colourWasOn = colour;
        if (colour)
        {
            const double kb = driveK * asymBias, t0 = std::tanh (kb), norm = 1.0 / (driveK * (1.0 - t0 * t0));
            for (int c = 0; c < channels; ++c)
            {
                float* w = os.upsample (c, comp[(size_t) c].data(), n);
                for (int j = 0; j < n * osFactor; ++j)
                    w[j] = (float) ((adaa.process (c, driveK * w[j] + kb, [] (double t) { return std::tanh (t); }, [] (double t) { return logCosh (t); }) - t0) * norm);
                os.downsample (c, wet[(size_t) c].data(), n);
            }
        }
        else
        {
            for (int c = 0; c < channels; ++c) { os.upsample (c, comp[(size_t) c].data(), n); os.downsample (c, wet[(size_t) c].data(), n); }
            dcX = {}; dcY = {};
        }

        // 3. clean delay + scaled, DC-blocked distortion, output gain, mix against the delayed dry
        for (int i = 0; i < n; ++i)
        {
            const double amt = smCol.next(), out = smOut.next(), mix = smMix.next();
            for (int c = 0; c < channels; ++c)
            {
                const double clean = cleanDelay.process (c, comp[(size_t) c][(size_t) i]);
                const double d = dryDelay.process (c, dry[(size_t) c][(size_t) i]);
                double w = clean;
                if (colour)
                {
                    const double diff = wet[(size_t) c][(size_t) i] - clean;
                    dcY[(size_t) c] = diff - dcX[(size_t) c] + dcR * dcY[(size_t) c];
                    dcX[(size_t) c] = diff;
                    w = clean + amt * dcY[(size_t) c];
                }
                const double o = d + mix * (w * out - d);
                ch[c][i] = (float) o;
                outPeak = std::max (outPeak, std::abs (o));
            }
        }
    }

    double fs = 48000.0, aRms = 0.0, aAtt = 0.0, tRel = 0.3, aMc = 0.0, aMd = 0.0, ratio = 3.0, dcR = 0.999, appliedHpf = -1.0;
    double inPeak = 0.0, outPeak = 0.0, minGr = 0.0, detMax = -240.0;
    std::array<double, 2> power {}, y {}, mem {}, dcX {}, dcY {};
    std::array<Biquad, 2> hpf;
    int channels = 2;
    bool colourWasOn = false;
    Stereo stereo = Stereo::Link;
    Params p;
    Oversampler os;
    Adaa1 adaa;
    DelayLine cleanDelay, dryDelay;
    std::array<std::array<float, chunk>, 2> comp {}, dry {}, wet {};
    GainSmoother smOut;
    LinearSmoother smThr, smMix, smCol;
};
} // namespace xaza::tub
