#pragma once

namespace xalza
{
//==============================================================================================
/** Multichannel circular delay read with third-order Lagrange interpolation. The fraction is kept
    centred (between the 2nd and 3rd tap), where the interpolator is passive (|H| <= 1), so it can
    sit inside a feedback loop. Delays in samples, at least 2. */
class FracDelay
{
public:
    void prepare (int numChannels, int maxDelaySamples)
    {
        int s = 1;
        while (s < maxDelaySamples + 8) s <<= 1;
        buf.assign ((size_t) juce::jmax (1, numChannels), std::vector<float> ((size_t) s, 0.0f));
        mask = s - 1;
        w = 0;
        maxDelay = (float) maxDelaySamples;
    }
    void reset() noexcept { for (auto& b : buf) std::fill (b.begin(), b.end(), 0.0f); w = 0; }
    /** Value written `delay` samples ago (delay 1 = the newest sample). */
    float read (int ch, float delay) const noexcept
    {
        delay = juce::jlimit (2.0f, maxDelay, delay);
        const auto d0 = (int) delay - 1;
        const auto t = delay - (float) d0;   // 1 <= t < 2
        const auto& b = buf[(size_t) ch];
        const auto x0 = b[(size_t) ((w - d0 + 1) & mask)], x1 = b[(size_t) ((w - d0) & mask)];
        const auto x2 = b[(size_t) ((w - d0 - 1) & mask)], x3 = b[(size_t) ((w - d0 - 2) & mask)];
        const auto t1 = t - 1.0f, t2 = t - 2.0f, t3 = t - 3.0f;
        return -x0 * t1 * t2 * t3 * (1.0f / 6.0f) + x1 * t * t2 * t3 * 0.5f
               - x2 * t * t1 * t3 * 0.5f + x3 * t * t1 * t2 * (1.0f / 6.0f);
    }
    /** Integer delay (>= 1), no interpolation. */
    float tap (int ch, int delay) const noexcept { return buf[(size_t) ch][(size_t) ((w - delay + 1) & mask)]; }
    void write (int ch, float x) noexcept      { buf[(size_t) ch][(size_t) ((w + 1) & mask)] = x; }
    /** After every channel's write(): the written samples become delay 1. */
    void advance() noexcept                    { w = (w + 1) & mask; }
    float getMaxDelay() const noexcept         { return maxDelay; }

private:
    std::vector<std::vector<float>> buf;
    int mask = 0, w = 0;
    float maxDelay = 2.0f;
};

//==============================================================================================
/** Ring buffer delay of an integer number of samples (latency alignment, lookahead). */
class SampleDelay
{
public:
    void prepare (int numChannels, int maxDelay)
    {
        size = juce::jmax (1, maxDelay + 1);
        ring.setSize (juce::jmax (1, numChannels), size);
        ring.clear();
        pos = 0;
        delay = 0;
    }
    void setDelay (int d) noexcept { delay = juce::jlimit (0, size - 1, d); }
    int getDelay() const noexcept  { return delay; }
    void reset() noexcept          { ring.clear(); pos = 0; }
    /** In place on a block of up to any length. */
    void process (juce::AudioBuffer<float>& b) noexcept
    {
        if (delay == 0) return;
        const auto n = b.getNumSamples(), ch = juce::jmin (b.getNumChannels(), ring.getNumChannels());
        int p = pos;
        for (int i = 0; i < n; ++i)
        {
            const auto r = (p - delay + size) % size;
            for (int c = 0; c < ch; ++c)
            {
                auto* d = b.getWritePointer (c);
                auto* rg = ring.getWritePointer (c);
                rg[p] = d[i];
                d[i] = rg[r];
            }
            p = (p + 1) % size;
        }
        pos = p;
    }

private:
    juce::AudioBuffer<float> ring;
    int size = 1, pos = 0, delay = 0;
};

//==============================================================================================
/** Sliding maximum over ~window seconds (16 sub-windows): a ripple-free level detector for
    steady tones above 1/window Hz, so gain decisions do not follow the waveform. */
class SlidingMax
{
public:
    void prepare (double fs, double windowSeconds)
    {
        subLen = juce::jmax (1, (int) std::round (windowSeconds * fs / numSub));
        reset();
    }
    void reset() noexcept { std::fill (std::begin (sub), std::end (sub), 0.0f); current = 0.0f; pos = count = 0; }
    float process (float x) noexcept
    {
        current = juce::jmax (current, x);
        auto m = current;
        for (auto v : sub) m = juce::jmax (m, v);
        if (++count >= subLen)
        {
            sub[pos] = current;
            pos = (pos + 1) % numSub;
            current = 0.0f;
            count = 0;
        }
        return m;
    }

private:
    static constexpr int numSub = 16;
    float sub[numSub] {}, current = 0.0f;
    int pos = 0, count = 0, subLen = 30;
};

//==============================================================================================
/** Noise gate / downward expander driven by a key level (linked peak of the key signal).
    Gate: opens on the instantaneous key peak crossing the threshold, closes once the 10 ms
    sliding maximum stays below threshold - hysteresis for the hold time (no chatter on low notes).
    Attack is a linear-amplitude ramp (click-free from silence), release a linear-in-dB fall over the
    release time for the whole range. Expander: ratio below threshold, limited to the range,
    smoothed in dB. step() returns the linear gain for the sample. */
class GateEngine
{
public:
    enum Mode { gate, expander };
    static juce::StringArray modeNames() { return { "Gate", "Expander" }; }

    int mode = gate;
    float thresholdDb = -40.0f, rangeDb = 40.0f, ratio = 4.0f, hysteresisDb = 4.0f;
    float attackMs = 0.5f, holdMs = 30.0f, releaseMs = 120.0f;

    void prepare (double newFs)
    {
        fs = newFs;
        detector.prepare (fs, 0.010);
        reset();
    }
    void reset() noexcept { detector.reset(); open = false; holdLeft = 0; gain = floorGain(); gainDbState = -rangeDb; }
    bool isOpen() const noexcept { return open; }

    float step (float keyPeak) noexcept
    {
        const auto slow = detector.process (keyPeak);
        const auto floorG = floorGain();
        if (mode == expander)
        {
            const auto levelDb = juce::Decibels::gainToDecibels (slow, -150.0f);
            const auto target = levelDb >= thresholdDb ? 0.0f
                              : juce::jmax (-rangeDb, (levelDb - thresholdDb) * (juce::jmax (1.0f, ratio) - 1.0f));
            const auto ms = target > gainDbState ? attackMs : releaseMs;
            const auto c = std::exp (-1.0f / (0.001f * juce::jmax (0.02f, ms) * (float) fs));
            gainDbState = target + (gainDbState - target) * c;
            gain = juce::Decibels::decibelsToGain (gainDbState, -200.0f);
            return gain;
        }

        const auto openLin = juce::Decibels::decibelsToGain (thresholdDb);
        const auto closeLin = juce::Decibels::decibelsToGain (thresholdDb - hysteresisDb);
        if (keyPeak >= openLin) { open = true; holdLeft = holdSamples(); }
        else if (open)
        {
            if (slow >= closeLin) holdLeft = holdSamples();
            else if (--holdLeft <= 0) open = false;
        }
        if (open)
        {
            const auto stepUp = (1.0f - floorG) / juce::jmax (1.0f, 0.001f * attackMs * (float) fs);
            gain = juce::jlimit (floorG, 1.0f, gain + stepUp);
        }
        else
        {
            const auto mul = std::pow (10.0f, -rangeDb / (20.0f * juce::jmax (1.0f, 0.001f * releaseMs * (float) fs)));
            gain = juce::jlimit (floorG, 1.0f, gain * mul);
        }
        gainDbState = juce::Decibels::gainToDecibels (gain, -200.0f);
        return gain;
    }

    float getGainDb() const noexcept { return gainDbState; }

private:
    float floorGain() const noexcept { return juce::Decibels::decibelsToGain (-rangeDb, -200.0f); }
    int holdSamples() const noexcept { return juce::jmax (1, (int) (0.001f * holdMs * (float) fs)); }

    double fs = 48000.0;
    SlidingMax detector;
    bool open = false;
    int holdLeft = 0;
    float gain = 0.0f, gainDbState = -40.0f;
};

//==============================================================================================
/** Linkwitz-Riley 24 dB/oct two-band split: low + high is an all-pass (flat magnitude, the phase
    of a crossover), and the two halves are in phase at every frequency, so a gain on one band
    never notches the other. */
class Lr4Split
{
public:
    void prepare (double newFs) { fs = newFs; reset(); lastHz = -1.0f; setFrequency (120.0f); }
    void reset() noexcept { l1.reset(); l2.reset(); h1.reset(); h2.reset(); }
    void setFrequency (float hz) noexcept
    {
        if (std::abs (hz - lastHz) < 1.0e-3f) return;
        lastHz = hz;
        const auto lp = BiquadCoeffs::make (BiquadCoeffs::lowPass, fs, hz, 0.70710678, 0.0);
        const auto hp = BiquadCoeffs::make (BiquadCoeffs::highPass, fs, hz, 0.70710678, 0.0);
        l1.setCoeffs (lp); l2.setCoeffs (lp);
        h1.setCoeffs (hp); h2.setCoeffs (hp);
    }
    void process (int ch, float x, float& low, float& high) noexcept
    {
        low = l2.process (ch, l1.process (ch, x));
        high = h2.process (ch, h1.process (ch, x));
    }

private:
    double fs = 48000.0;
    float lastHz = -1.0f;
    Biquad l1, l2, h1, h2;
};

//==============================================================================================
/** Original 8-line feedback delay network reverb (no algorithm clone): input diffusion
    (4 Schroeder all-passes per side), Hadamard mixing, per-line three-band absorption set from
    the decay time (RT60) with a bass multiplier and a high-frequency damping frequency, slow
    per-line modulation (passive Lagrange reads), early reflections from a tapped delay. */
class FdnReverb
{
public:
    static constexpr int numLines = 8;

    float sizeScale = 1.0f;   // 0.3 .. 1.6
    float decaySeconds = 1.8f, bassMult = 1.0f, dampHz = 7000.0f, modAmount = 0.3f, diffusion = 0.7f;

    void prepare (double newFs)
    {
        fs = newFs;
        const auto maxLine = (int) std::ceil (fs * (baseMs[numLines - 1] * 1.6 * 0.001 + 0.004)) + 8;
        lines.prepare (numLines, maxLine);
        for (int s = 0; s < 2; ++s)
            for (int k = 0; k < 4; ++k)
            {
                auto& ap = diffusers[s][k];
                ap.len = juce::jmax (2, (int) std::round (apMs[s][k] * 0.001 * fs));
                ap.buf.assign ((size_t) ap.len, 0.0f);
                ap.pos = 0;
            }
        erDelay.prepare (2, (int) std::ceil (fs * 0.12 * 1.6) + 8);
        for (int k = 0; k < numLines; ++k)
        {
            lfoPhase[k] = (double) k / numLines;
            lfoInc[k] = (0.13 + 0.071 * k) / fs;
            curLen[k] = (float) (baseMs[k] * sizeScale * 0.001 * fs);
        }
        reset();
    }

    void reset() noexcept
    {
        lines.reset();
        erDelay.reset();
        for (auto& side : diffusers) for (auto& ap : side) { std::fill (ap.buf.begin(), ap.buf.end(), 0.0f); ap.pos = 0; }
        for (auto& s : lpLow) s = 0.0f;
        for (auto& s : lpHigh) s = 0.0f;
    }

    /** Control rate: recompute absorption from decay / damping / size. */
    void update() noexcept
    {
        const auto cLow = (float) std::exp (-juce::MathConstants<double>::twoPi * 250.0 / fs);
        const auto cHigh = (float) std::exp (-juce::MathConstants<double>::twoPi * juce::jmin ((double) dampHz, fs * 0.45) / fs);
        coefLow = cLow; coefHigh = cHigh;
        const auto rtMid = juce::jmax (0.05f, decaySeconds);
        const auto rtLow = rtMid * bassMult, rtHigh = juce::jmax (0.05f, rtMid * 0.3f);
        for (int k = 0; k < numLines; ++k)
        {
            const auto lenSec = (float) (baseMs[k] * sizeScale * 0.001);
            gMid[k] = std::pow (10.0f, -3.0f * lenSec / rtMid);
            gLow[k] = std::pow (10.0f, -3.0f * lenSec / rtLow);
            gHigh[k] = std::pow (10.0f, -3.0f * lenSec / rtHigh);
            targetLen[k] = (float) (baseMs[k] * sizeScale * 0.001 * fs);
        }
        apGain = 0.45f + 0.3f * juce::jlimit (0.0f, 1.0f, diffusion);
        erScale = 0.5f + 0.7f * sizeScale;
    }

    /** One stereo sample in (already pre-delayed), late and early outputs. */
    void process (float inL, float inR, float& lateL, float& lateR, float& earlyL, float& earlyR) noexcept
    {
        // early reflections: taps of the (undiffused) input
        erDelay.write (0, inL);
        erDelay.write (1, inR);
        erDelay.advance();
        earlyL = earlyR = 0.0f;
        for (int t = 0; t < numEr; ++t)
        {
            const auto dl = juce::jmax (2.0f, (float) (erMs[0][t] * erScale * 0.001 * fs));
            const auto dr = juce::jmax (2.0f, (float) (erMs[1][t] * erScale * 0.001 * fs));
            earlyL += erGain[t] * erDelay.read (t % 2 == 0 ? 0 : 1, dl);
            earlyR += erGain[t] * erDelay.read (t % 2 == 0 ? 1 : 0, dr);
        }

        // input diffusion
        float dL = inL, dR = inR;
        for (int k = 0; k < 4; ++k) { dL = allpass (diffusers[0][k], dL); dR = allpass (diffusers[1][k], dR); }

        // read the lines (modulated, interpolated)
        float y[numLines];
        const auto depth = modAmount * 0.0012f * (float) fs;   // up to 1.2 ms
        for (int k = 0; k < numLines; ++k)
        {
            curLen[k] += (targetLen[k] - curLen[k]) * 0.0005f;   // size glides (~40 ms)
            lfoPhase[k] += lfoInc[k];
            if (lfoPhase[k] >= 1.0) lfoPhase[k] -= 1.0;
            const auto m = depth * (0.5f + 0.5f * (float) std::sin (juce::MathConstants<double>::twoPi * lfoPhase[k]));
            y[k] = lines.read (k, curLen[k] + m + 2.0f);
        }

        // outputs: two orthogonal sign patterns
        lateL = lateR = 0.0f;
        for (int k = 0; k < numLines; ++k)
        {
            lateL += outSignL[k] * y[k];
            lateR += outSignR[k] * y[k];
        }
        lateL *= 0.62f; lateR *= 0.62f;

        // absorption: three bands from two one-pole splits; with gLow >= gMid >= gHigh (or the bass
        // multiplier below 1) the magnitude never exceeds the largest gain, so the loop stays stable
        for (int k = 0; k < numLines; ++k)
        {
            lpLow[k] = y[k] + (lpLow[k] - y[k]) * coefLow;
            lpHigh[k] = y[k] + (lpHigh[k] - y[k]) * coefHigh;
            const auto low = lpLow[k], high = y[k] - lpHigh[k], mid = lpHigh[k] - lpLow[k];
            y[k] = gLow[k] * low + gMid[k] * mid + gHigh[k] * high;
        }

        // Hadamard 8 (fast Walsh-Hadamard), normalised
        hadamard (y);
        for (int k = 0; k < numLines; ++k)
            lines.write (k, y[k] + (k % 2 == 0 ? dL : dR) * inSign[k] * 0.5f);
        lines.advance();
    }

private:
    struct Allpass { std::vector<float> buf; int len = 1, pos = 0; };
    float allpass (Allpass& a, float x) noexcept
    {
        const auto d = a.buf[(size_t) a.pos];
        const auto w = x + apGain * d;
        a.buf[(size_t) a.pos] = w;
        a.pos = (a.pos + 1) % a.len;
        return d - apGain * w;
    }
    static void hadamard (float* v) noexcept
    {
        for (int h = 1; h < numLines; h <<= 1)
            for (int i = 0; i < numLines; i += h * 2)
                for (int j = i; j < i + h; ++j)
                {
                    const auto a = v[j], b = v[j + h];
                    v[j] = a + b;
                    v[j + h] = a - b;
                }
        const auto n = 0.35355339f;   // 1/sqrt(8)
        for (int k = 0; k < numLines; ++k) v[k] *= n;
    }

    static constexpr double baseMs[numLines] = { 29.7, 35.3, 39.1, 43.7, 47.9, 53.3, 59.9, 67.1 };
    static constexpr double apMs[2][4] = { { 4.71, 3.59, 12.73, 9.31 }, { 4.97, 3.83, 11.89, 8.71 } };
    static constexpr int numEr = 8;
    static constexpr double erMs[2][numEr] = { { 3.1, 7.9, 11.3, 17.9, 23.7, 31.3, 41.9, 53.1 },
                                               { 4.3, 6.7, 13.1, 19.3, 27.1, 33.7, 44.3, 57.7 } };
    static constexpr float erGain[numEr] = { 0.62f, -0.5f, 0.42f, -0.35f, 0.28f, -0.22f, 0.17f, -0.13f };
    static constexpr float outSignL[numLines] = { 1, -1, 1, -1, 1, -1, 1, -1 };
    static constexpr float outSignR[numLines] = { 1, 1, -1, -1, 1, 1, -1, -1 };
    static constexpr float inSign[numLines] = { 1, 1, -1, 1, 1, -1, -1, -1 };

    double fs = 48000.0;
    FracDelay lines, erDelay;
    Allpass diffusers[2][4];
    float gLow[numLines] {}, gMid[numLines] {}, gHigh[numLines] {}, lpLow[numLines] {}, lpHigh[numLines] {};
    float curLen[numLines] {}, targetLen[numLines] {};
    double lfoPhase[numLines] {}, lfoInc[numLines] {};
    float coefLow = 0.0f, coefHigh = 0.0f, apGain = 0.6f, erScale = 1.0f;
};
} // namespace xalza

namespace xalza
{
//==============================================================================================
/** Analog-style colour for the XAZA MIX plugins: low-order harmonics from a third-order
    polynomial (tangent-extended beyond its range, so hot peaks never hard-clip), run at 2x on a
    linear-phase oversampler, plus a small model-specific tonal print. Amount 0 = exact delay
    (crossfaded, the oversampled path keeps running). The optional level compensation measures the
    stage's own input and output (1.5 s windows, 0.3 s glide), so it only undoes what the colour adds. */
class ColorStage
{
public:
    enum Model { tape, tube, console };
    static juce::StringArray modelNames() { return { "Tape", "Tube", "Console" }; }
    static constexpr int tapsPerPhase = 64;
    static constexpr double cutoff = 0.95;   // passband to 21.6 kHz: 2nd harmonics of the top octave fold above 20 kHz

    void prepare (double newFs, int maxBlock, int numChannels)
    {
        fs = newFs;
        channels = juce::jmax (1, juce::jmin (2, numChannels));
        os.prepare (channels, 2, tapsPerPhase, maxBlock, cutoff, 10.0);
        dc.prepare (fs * 2.0, channels, 8.0);
        dry.prepare (channels, os.getLatencyInSamples());
        dry.setDelay (os.getLatencyInSamples());
        scratch.setSize (channels, maxBlock);
        lowF.reset(); highF.reset();
        lastModel = -1; lastAmount = -1.0f;
        fade = 0.0f;
        fadeStep = 1.0f / (0.010f * (float) fs);
        meanIn = meanOut = 0.0; learned = 0;
        gain = prevGain = 1.0f;
        cellPos = 0; cellIn = cellOut = 0.0;
        glide = 1.0f - std::exp (-(float) cell / (0.3f * (float) fs));
        release = std::exp (-(float) cell / (0.05f * (float) fs));
    }
    int getLatencySamples() const noexcept { return os.getLatencyInSamples(); }
    float getCompensationDb() const noexcept { return juce::Decibels::gainToDecibels (gain); }

    /** In place on one sub-block. amount 0..1. */
    void process (juce::AudioBuffer<float>& buffer, float amount, int model, bool compensate) noexcept
    {
        const int n = buffer.getNumSamples(), ch = juce::jmin (channels, buffer.getNumChannels());
        if (scratch.getNumSamples() < n) return;
        juce::AudioBuffer<float> dv (scratch.getArrayOfWritePointers(), ch, 0, n);
        for (int c = 0; c < ch; ++c) dv.copyFrom (c, 0, buffer, c, 0, n);
        dry.process (dv);   // exact delayed input (amount 0, and the reference for the compensation)

        updateFilters (amount, model);
        const auto k = coeffs (model);
        const auto c2 = k.c2 * amount, c3 = k.c3 * amount;
        juce::dsp::AudioBlock<float> block (buffer);
        auto sub = block.getSubsetChannelBlock (0, (size_t) ch);
        lowF.process (sub);
        highF.process (sub);
        auto up = os.processSamplesUp (sub);
        for (size_t c = 0; c < up.getNumChannels(); ++c)
        {
            auto* d = up.getChannelPointer (c);
            for (size_t i = 0; i < up.getNumSamples(); ++i)
            {
                const auto u = d[i] * headroom;
                // DC-block only the generated distortion: the dry path (and the bass) stays untouched
                d[i] = (u + dc.process ((int) c, shape (u, c2, c3) - u)) / headroom;
            }
        }
        os.processSamplesDown (sub);

        // crossfade to the exact delay when the colour is off
        const auto target = amount > 0.0f ? 1.0f : 0.0f;
        if (fade != target || target == 0.0f)
        {
            float f = fade;
            for (int c = 0; c < ch; ++c)
            {
                f = fade;
                auto* w = buffer.getWritePointer (c);
                const auto* d = dv.getReadPointer (c);
                for (int i = 0; i < n; ++i)
                {
                    f = target > f ? juce::jmin (target, f + fadeStep) : juce::jmax (target, f - fadeStep);
                    w[i] = d[i] + (w[i] - d[i]) * f;
                }
            }
            fade = f;
        }

        // level compensation of this stage only, on a fixed 32-sample grid (same result whatever
        // the host block size): energies per cell, gain target updated per cell, ramped across it
        for (int i = 0; i < n; ++i)
        {
            for (int c = 0; c < ch; ++c)
            {
                const auto a = dv.getSample (c, i), b = buffer.getSample (c, i);
                cellIn += (double) a * a; cellOut += (double) b * b;
            }
            const auto g = prevGain + (gain - prevGain) * (float) (cellPos + 1) / (float) cell;
            if (g != 1.0f)
                for (int c = 0; c < ch; ++c) buffer.setSample (c, i, buffer.getSample (c, i) * g);
            if (++cellPos < cell) continue;
            cellPos = 0;
            const auto eIn = cellIn / cell, eOut = cellOut / cell;
            cellIn = cellOut = 0.0;
            prevGain = gain;
            if (compensate && fade > 0.0f)
            {
                if (eIn > 1.0e-8)
                {
                    ++learned;
                    const auto b = juce::jmax ((double) cell / (1.5 * fs), 1.0 / (double) learned);
                    meanIn += (eIn - meanIn) * b;
                    meanOut += (eOut - meanOut) * b;
                }
                if (meanOut > 1.0e-12 && learned > 0)
                {
                    const auto want = juce::jlimit (0.5f, 2.0f, (float) std::sqrt (meanIn / meanOut));
                    gain = gain * std::pow (want / gain, glide);
                }
            }
            else
                gain = 1.0f + (gain - 1.0f) * release;
        }
    }

private:
    struct Coeffs { float c2, c3, lowHz, lowDb, highHz, highDb; };
    static Coeffs coeffs (int model) noexcept
    {
        switch (model)
        {
            case tube:    return { 0.30f, 0.06f, 120.0f, 0.6f, 9000.0f, 0.5f };    // 2nd harmonic, warm lows, open top
            case console: return { 0.08f, 0.22f, 40.0f, -0.3f, 12000.0f, 0.4f };   // 3rd harmonic, tighter subs, air
            default:      return { 0.04f, 0.28f, 70.0f, 0.8f, 14000.0f, -1.0f };   // tape: 3rd harmonic, head bump, soft top
        }
    }
    /** u + c2 u^2 - c3 u^3 on |u| <= 1, tangent line beyond (C1, no hard clip). */
    static float shape (float u, float c2, float c3) noexcept
    {
        if (u > 1.0f)  { const auto y1 = 1.0f + c2 - c3, d1 = 1.0f + 2.0f * c2 - 3.0f * c3; return y1 + d1 * (u - 1.0f); }
        if (u < -1.0f) { const auto y1 = -1.0f + c2 + c3, d1 = 1.0f - 2.0f * c2 - 3.0f * c3; return y1 + d1 * (u + 1.0f); }
        return u + c2 * u * u - c3 * u * u * u;
    }
    void updateFilters (float amount, int model) noexcept
    {
        if (model == lastModel && std::abs (amount - lastAmount) < 1.0e-4f) return;
        lastModel = model; lastAmount = amount;
        const auto k = coeffs (model);
        lowF.setCoeffs (BiquadCoeffs::make (model == tape ? BiquadCoeffs::peak : BiquadCoeffs::lowShelf, fs, k.lowHz, model == tape ? 0.9 : 0.7, k.lowDb * amount));
        highF.setCoeffs (BiquadCoeffs::make (BiquadCoeffs::highShelf, fs, k.highHz, 0.7, k.highDb * amount));
    }

    static constexpr float headroom = 0.7f;   // 0 dBFS -> u = 0.7
    static constexpr int cell = 32;
    int cellPos = 0;
    double cellIn = 0.0, cellOut = 0.0;
    float glide = 0.0f, release = 0.0f;
    double fs = 48000.0, meanIn = 0.0, meanOut = 0.0;
    int channels = 2, lastModel = -1, learned = 0;
    float lastAmount = -1.0f, fade = 0.0f, fadeStep = 0.001f, gain = 1.0f, prevGain = 1.0f;
    LinearOversampler os;
    DcBlocker dc;
    SampleDelay dry;
    Biquad lowF, highF;
    juce::AudioBuffer<float> scratch;
};
} // namespace xalza
