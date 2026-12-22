// XAZA LOUDNESS ANALYZER (catalogue 058) - analysis engine. C++20, no JUCE, no allocation in process().
// The audio passes through untouched (bit-exact, zero latency). Measures, per ITU-R BS.1770 / EBU R128:
//   momentary (400 ms), short-term (3 s), gated integrated, loudness range (EBU Tech 3342),
//   max momentary / short-term, true peak (oversampled to >= 192 kHz), sample peak, PLR,
//   and a 100 ms history of momentary and short-term loudness for the editor.
#pragma once
#include "xazadsp/XazaDSP.h"
#include <array>
#include <atomic>

namespace xaza::lufs
{
using namespace xaza::dsp;

/** Delivery targets. Streaming values are the platforms' published normalisation references as reported
    by public sources (INFERIDO, they can change); EBU R128 and ATSC A/85 are standards (CONFIRMADO). */
struct Target { const char* name; double lufs, truePeakDb; };
inline constexpr std::array<Target, 10> targets { {
    { "Spotify",       -14.0, -1.0 },
    { "Apple Music",   -16.0, -1.0 },
    { "YouTube",       -14.0, -1.0 },
    { "Tidal",         -14.0, -1.0 },
    { "Amazon Music",  -14.0, -2.0 },
    { "Deezer",        -15.0, -1.0 },
    { "EBU R128",      -23.0, -1.0 },
    { "ATSC A/85",     -24.0, -2.0 },
    { "Club / CD",      -9.0, -0.3 },
    { "Custom",        -14.0, -1.0 },
} };

/** Gain that would place the programme on the target without exceeding the true-peak limit (no limiting). */
inline double suggestedGainDb (double integratedLufs, double maxTruePeakDb, double targetLufs, double targetTpDb) noexcept
{
    if (integratedLufs <= LoudnessMeter::floorLufs + 1.0) return 0.0;
    const double toTarget = targetLufs - integratedLufs;
    const double tpRoom = maxTruePeakDb > -200.0 ? targetTpDb - maxTruePeakDb : toTarget;
    return std::min (toTarget, tpRoom);
}

struct Readings
{
    std::atomic<float> momentary { -200.0f }, shortTerm { -200.0f }, integrated { -200.0f }, range { 0.0f },
                       maxMomentary { -200.0f }, maxShortTerm { -200.0f }, truePeakDb { -200.0f }, samplePeakDb { -200.0f },
                       truePeakShortDb { -200.0f };   // true peak of the last ~100 ms (for the live meter)
    std::atomic<double> seconds { 0.0 };              // measured (integrated) time
};

class Engine
{
public:
    static constexpr int historySize = 6000;   // 10 minutes of 100 ms points
    Readings readings;
    /** History ring (written by the audio thread, read by the editor). */
    std::array<std::atomic<float>, historySize> histM {}, histS {};
    std::atomic<int> histWrite { 0 }, histCount { 0 };

    void prepare (double sampleRate, int numChannels)
    {
        fs = sampleRate;
        channels = std::clamp (numChannels, 1, 2);
        meter.prepare (fs, channels);
        tp.prepare (fs, channels);
        segLen = (int) std::lround (fs * 0.1);
        resetMeasurement();
    }

    /** Thread-safe request (any thread); executed at the start of the next process() call. */
    void requestReset() noexcept { resetRequested.store (true); }
    void setPaused (bool p) noexcept { paused = p; }

    /** Measures the block; the audio is not modified. */
    void process (const float* const* ch, int n) noexcept
    {
        if (resetRequested.exchange (false)) resetMeasurement();
        if (paused || n <= 0) return;
        float frame[2] = { 0.0f, 0.0f };
        for (int i = 0; i < n; ++i)
        {
            for (int c = 0; c < channels; ++c)
            {
                float x = ch[c][i];
                if (! std::isfinite (x)) x = 0.0f;   // a NaN must not poison the integrated value
                frame[c] = x;
                samplePk = std::max (samplePk, (double) std::abs (x));
                const double t = tp.process (c, x);
                tpRecent = std::max (tpRecent, t);
            }
            meter.processFrame (frame);
            ++frames;
            if (++segCount == segLen)
            {
                segCount = 0;
                pushHistory();
                tpShort = tpRecent; tpRecent = 0.0;
            }
        }
        publish();
    }

    void resetMeasurement() noexcept
    {
        meter.reset();
        tp.reset();
        samplePk = 0.0; tpRecent = tpShort = 0.0; frames = 0; segCount = 0;
        for (auto& h : histM) h.store (-200.0f, std::memory_order_relaxed);
        for (auto& h : histS) h.store (-200.0f, std::memory_order_relaxed);
        histWrite.store (0); histCount.store (0);
        publish();
    }

    const LoudnessMeter& loudness() const noexcept { return meter; }

private:
    void pushHistory() noexcept
    {
        const int w = histWrite.load (std::memory_order_relaxed);
        histM[(size_t) w].store ((float) meter.getMomentary(), std::memory_order_relaxed);
        histS[(size_t) w].store ((float) meter.getShortTerm(), std::memory_order_relaxed);
        histWrite.store ((w + 1) % historySize, std::memory_order_release);
        histCount.store (std::min (historySize, histCount.load (std::memory_order_relaxed) + 1), std::memory_order_release);
    }

    void publish() noexcept
    {
        readings.momentary.store ((float) meter.getMomentary());
        readings.shortTerm.store ((float) meter.getShortTerm());
        readings.integrated.store ((float) meter.getIntegrated());
        readings.range.store ((float) meter.getLoudnessRange());
        readings.maxMomentary.store ((float) meter.getMaxMomentary());
        readings.maxShortTerm.store ((float) meter.getMaxShortTerm());
        readings.truePeakDb.store ((float) gainToDb (tp.getMaxTruePeak(), -200.0));
        readings.samplePeakDb.store ((float) gainToDb (samplePk, -200.0));
        readings.truePeakShortDb.store ((float) gainToDb (std::max (tpShort, tpRecent), -200.0));
        readings.seconds.store ((double) frames / fs);
    }

    double fs = 48000.0;
    int channels = 2, segLen = 4800, segCount = 0;
    long long frames = 0;
    LoudnessMeter meter;
    TruePeakDetector tp;
    double samplePk = 0.0, tpRecent = 0.0, tpShort = 0.0;
    bool paused = false;
    std::atomic<bool> resetRequested { false };
};
} // namespace xaza::lufs
