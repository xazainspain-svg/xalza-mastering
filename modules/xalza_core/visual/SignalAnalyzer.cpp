namespace xalza
{
SignalAnalyzer::SignalAnalyzer()
{
    bufL.assign (fftSize, 0.0f);
    bufR.assign (fftSize, 0.0f);
    newL.assign (AudioTap::capacity / 2, 0.0f);
    newR.assign (AudioTap::capacity / 2, 0.0f);
    fftData.assign (fftSize * 2, 0.0f);
    mag.assign (numBins, 0.0f);
    prevMag.assign (numBins, 0.0f);
    specDb.assign (numBins, -120.0f);
    bandMax.fill (1.0e-4f);
}

void SignalAnalyzer::update (AudioTap& tap, float dt)
{
    const auto numNew = tap.readNew (newL.data(), newR.data(), (int) newL.size());
    tap.readLatest (bufL.data(), bufR.data(), fftSize);
    analyse (bufL.data(), bufR.data(), fftSize, numNew, tap.getSampleRate(), dt);
}

void SignalAnalyzer::analyse (const float* l, const float* r, int numFrames, int numNewFrames, double sampleRate, float dt)
{
    sr = sampleRate;
    dt = juce::jlimit (1.0e-3f, 0.1f, dt);
    f.time += dt;
    const auto g = sensitivity;

    if (l != bufL.data())
    {
        const auto n = juce::jmin (numFrames, fftSize);
        std::fill (bufL.begin(), bufL.end(), 0.0f);
        std::fill (bufR.begin(), bufR.end(), 0.0f);
        std::copy (l + numFrames - n, l + numFrames, bufL.begin() + (fftSize - n));
        std::copy (r + numFrames - n, r + numFrames, bufR.begin() + (fftSize - n));
    }

    // ---- level, envelope and stereo image on the most recent ~1/30 s ------------------------
    const auto recent = juce::jlimit (256, fftSize, numNewFrames > 0 ? numNewFrames : (int) (sr / 30.0));
    double sumL = 0, sumR = 0, sumLR = 0, sumM = 0, sumS = 0;
    float pk = 0.0f;
    for (int i = fftSize - recent; i < fftSize; ++i)
    {
        const auto a = bufL[(size_t) i] * g, b = bufR[(size_t) i] * g;
        sumL += a * a; sumR += b * b; sumLR += a * b;
        const auto m = 0.5f * (a + b), s = 0.5f * (a - b);
        sumM += m * m; sumS += s * s;
        pk = juce::jmax (pk, std::abs (a), std::abs (b));
    }
    f.rms = (float) std::sqrt ((sumL + sumR) / (2.0 * recent));
    f.peak = pk;
    f.rmsDb = juce::Decibels::gainToDecibels (f.rms, -100.0f);
    f.peakDb = juce::Decibels::gainToDecibels (f.peak, -100.0f);
    const auto envTarget = juce::jlimit (0.0f, 1.0f, (f.rmsDb + 60.0f) / 60.0f);
    f.envelope += (envTarget - f.envelope) * (envTarget > f.envelope ? 0.6f : 1.0f - std::exp (-dt / 0.25f));
    const auto denom = std::sqrt (sumL * sumR);
    const auto corr = denom > 1.0e-12 ? (float) (sumLR / denom) : 1.0f;
    f.correlation += (corr - f.correlation) * 0.3f;
    {   // meters: integrate every new sample (the newest numNewFrames of the buffer)
        const auto nNew = juce::jlimit (0, fftSize, numNewFrames);
        const auto k = 1.0 - std::exp (-1.0 / (0.3 * sr));
        for (int i = fftSize - nNew; i < fftSize; ++i)
        {
            const double a = bufL[(size_t) i], b = bufR[(size_t) i];
            msL += (a * a - msL) * k; msR += (b * b - msR) * k; msLR += (a * b - msLR) * k;
        }
        f.rmsMeterDb = juce::Decibels::gainToDecibels ((float) std::sqrt (0.5 * (msL + msR)), -100.0f);
        const auto d = std::sqrt (msL * msR);
        f.correlationMeter = d > 1.0e-10 ? (float) juce::jlimit (-1.0, 1.0, msLR / d) : 1.0f;
    }
    f.width = (sumM + sumS) > 1.0e-12 ? (float) (sumS / (sumM + sumS)) : 0.0f;
    f.balance = (sumL + sumR) > 1.0e-12 ? (float) ((sumR - sumL) / (sumL + sumR)) : 0.0f;

    // ---- spectrum (mid signal) ---------------------------------------------------------------
    for (int i = 0; i < fftSize; ++i)
        fftData[(size_t) i] = 0.5f * (bufL[(size_t) i] + bufR[(size_t) i]) * g;
    std::fill (fftData.begin() + fftSize, fftData.end(), 0.0f);
    window.multiplyWithWindowingTable (fftData.data(), (size_t) fftSize);
    fft.performFrequencyOnlyForwardTransform (fftData.data());

    const auto norm = 2.0f / (float) fftSize;   // JUCE normalises the Hann window to unit coherent gain; one-sided x2
    const auto binHz = (float) sr / (float) fftSize;
    double flux = 0, lowFlux = 0, weighted = 0, total = 0;
    std::array<double, AudioFeatures::numBands> bandSum {};
    const float edges[] = { 20.0f, 60.0f, 250.0f, 500.0f, 2000.0f, 6000.0f, 20000.0f };
    const auto specDecay = 1.0f - std::exp (-dt / 0.12f);

    for (int k = 1; k < numBins; ++k)
    {
        const auto m = fftData[(size_t) k] * norm;
        mag[(size_t) k] = m;
        const auto diff = m - prevMag[(size_t) k];
        const auto hz = (float) k * binHz;
        if (diff > 0.0f) { flux += diff; if (hz < 180.0f) lowFlux += diff; }
        prevMag[(size_t) k] = m;

        const auto p = (double) m * m;
        weighted += p * hz;
        total += p;
        for (int b = 0; b < AudioFeatures::numBands; ++b)
            if (hz >= edges[b] && hz < edges[b + 1]) { bandSum[(size_t) b] += p; break; }

        auto& s = specDb[(size_t) k];
        (void) s;
    }
    // sine-calibrated display: power of the Hann main lobe around each bin (k-2..k+2),
    // divided by its bin-centred value (1 + 2 * 0.25) -> no scalloping loss between bins
    for (int k = 1; k < numBins; ++k)
    {
        double p = 0.0;
        for (int j = juce::jmax (1, k - 2); j <= juce::jmin (numBins - 1, k + 2); ++j) p += (double) mag[(size_t) j] * mag[(size_t) j];
        const auto db = juce::Decibels::gainToDecibels ((float) std::sqrt (p / 1.5), -120.0f);
        auto& s = specDb[(size_t) k];
        s = db > s ? db : s + (db - s) * specDecay;   // fast attack, smooth fall
    }

    f.centroidHz = total > 1.0e-12 ? (float) (weighted / total) : 0.0f;
    f.centroid = f.centroidHz > 20.0f ? juce::jlimit (0.0f, 1.0f, std::log10 (f.centroidHz / 20.0f) / 3.0f) : 0.0f;

    for (int b = 0; b < AudioFeatures::numBands; ++b)
    {
        const auto e = (float) std::sqrt (bandSum[(size_t) b]);
        // auto-ranging: each band normalised to its own recent maximum (slow decay)
        bandMax[(size_t) b] = juce::jmax (e, bandMax[(size_t) b] * std::exp (-dt / 8.0f), 1.0e-4f);
        const auto v = juce::jlimit (0.0f, 1.0f, e / bandMax[(size_t) b]) * juce::jlimit (0.0f, 1.0f, (f.rmsDb + 70.0f) / 30.0f);
        f.bandsFast[(size_t) b] = v;
        auto& s = f.bands[(size_t) b];
        s += (v - s) * (v > s ? 0.5f : 1.0f - std::exp (-dt / 0.3f));
    }

    // ---- onsets (adaptive threshold on spectral flux) and tempo -------------------------------
    const auto fl = (float) flux;
    fluxMax = juce::jmax (fl, fluxMax * std::exp (-dt / 10.0f), 1.0e-6f);
    f.flux = fl / fluxMax;
    sinceOnset += dt;
    f.onset = fl > fluxAvg * 1.6f + fluxMax * 0.08f && sinceOnset > 0.12f && f.rmsDb > -60.0f;
    fluxAvg += (fl - fluxAvg) * (1.0f - std::exp (-dt / 0.5f));
    if (f.onset)
    {
        f.transient = 1.0f;
        sinceOnset = 0.0f;
    }
    else
    {
        f.transient *= std::exp (-dt / 0.15f);
    }

    // beats: same detector on the low band only (kick / bass), so hi-hats don't halve the tempo
    const auto lf = (float) lowFlux;
    lowFluxMax = juce::jmax (lf, lowFluxMax * std::exp (-dt / 10.0f), 1.0e-6f);
    sinceBeat += dt;
    const auto beat = lf > lowFluxAvg * 1.6f + lowFluxMax * 0.15f && sinceBeat > 0.25f && f.rmsDb > -60.0f;
    lowFluxAvg += (lf - lowFluxAvg) * (1.0f - std::exp (-dt / 0.5f));
    if (beat)
    {
        auto interval = f.time - lastOnsetTime;
        while (interval > 1.0f && beatInterval > 0.0f && interval > beatInterval * 1.5f)
            interval *= 0.5f;   // a missed beat counts as two
        if (interval > 0.27f && interval < 1.5f)   // 40..220 BPM
            beatInterval = beatInterval <= 0.0f ? interval : beatInterval + (interval - beatInterval) * 0.2f;
        lastOnsetTime = f.time;
        sinceBeat = 0.0f;
    }
    if (beatInterval > 0.0f)
    {
        f.bpm = 60.0f / beatInterval;
        f.beatPhase = std::fmod ((f.time - lastOnsetTime) / beatInterval, 1.0f);
    }
}
} // namespace xalza
