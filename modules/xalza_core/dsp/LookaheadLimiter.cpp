namespace xalza
{
void LookaheadLimiter::prepare (double newSampleRate, int numChannels, double lookaheadMs)
{
    jassert (numChannels <= maxChannels);
    sampleRate = newSampleRate;
    numCh = juce::jmin (numChannels, maxChannels);
    lookahead = juce::jmax (1, (int) std::round (lookaheadMs * 0.001 * sampleRate));
    qCap = lookahead + 2;

    paths.assign ((size_t) numCh, {});
    for (auto& p : paths)
    {
        p.qValue.assign ((size_t) qCap, 1.0f);
        p.qIndex.assign ((size_t) qCap, 0);
        p.boxBuf.assign ((size_t) lookahead, 1.0f);
        p.delay.assign ((size_t) lookahead + 1, 0.0f);
    }
    reset();
}

void LookaheadLimiter::reset()
{
    for (auto& p : paths)
    {
        std::fill (p.boxBuf.begin(), p.boxBuf.end(), 1.0f);
        std::fill (p.delay.begin(), p.delay.end(), 0.0f);
        p.qHead = p.qTail = 0;
        p.boxSum = (double) lookahead;
        p.fast = p.slow = 1.0f;
    }
    boxPos = delayPos = 0;
    sampleIndex = 0;
}

void LookaheadLimiter::setReleaseMs (float ms) noexcept
{
    const auto t = juce::jmax (0.1f, ms) * 0.001;
    releaseCoeff = (float) std::exp (-1.0 / (t * sampleRate));
    slowCoeff = (float) std::exp (-1.0 / (t * 10.0 * sampleRate));
}

void LookaheadLimiter::process (const juce::dsp::AudioBlock<float>& block) noexcept
{
    const auto channels = juce::jmin ((int) block.getNumChannels(), numCh);
    const auto numSamples = (int) block.getNumSamples();
    const auto window = (int64_t) lookahead + 1;
    const auto invL = 1.0 / (double) lookahead;
    const auto delaySize = lookahead + 1;
    float minGain = 1.0f;
    std::array<float, maxChannels> required {};

    for (int i = 0; i < numSamples; ++i)
    {
        // 1. per-channel required gain, blended towards the linked (minimum) gain
        float linked = 1.0f;
        for (int ch = 0; ch < channels; ++ch)
        {
            const auto peak = std::abs (block.getSample (ch, i));
            required[(size_t) ch] = peak > ceiling ? ceiling / peak : 1.0f;
            linked = juce::jmin (linked, required[(size_t) ch]);
        }

        const auto refresh = boxPos == lookahead - 1;
        const auto readPos = (delayPos + 1) % delaySize;

        for (int ch = 0; ch < channels; ++ch)
        {
            auto& p = paths[(size_t) ch];
            const auto r = required[(size_t) ch] + (linked - required[(size_t) ch]) * link;  // <= own

            // 2. sliding minimum over the last L+1 samples
            while (p.qHead != p.qTail && p.qValue[(size_t) ((p.qTail - 1 + qCap) % qCap)] >= r)
                p.qTail = (p.qTail - 1 + qCap) % qCap;
            p.qValue[(size_t) p.qTail] = r;
            p.qIndex[(size_t) p.qTail] = sampleIndex;
            p.qTail = (p.qTail + 1) % qCap;
            while (p.qIndex[(size_t) p.qHead] <= sampleIndex - window)
                p.qHead = (p.qHead + 1) % qCap;
            const auto held = p.qValue[(size_t) p.qHead];

            // 3. release (fast falls instantly; auto release recovers fast only up to the slow level)
            p.slow = held + (p.slow - held) * slowCoeff;
            const auto target = held + (juce::jmin (held, p.slow) - held) * autoRelease;   // <= held
            p.fast = target < p.fast ? target : target + (p.fast - target) * releaseCoeff;

            // 4. moving average -> smooth attack ramp
            p.boxSum += (double) p.fast - (double) p.boxBuf[(size_t) boxPos];
            p.boxBuf[(size_t) boxPos] = p.fast;
            if (refresh)   // stop floating point drift
            {
                p.boxSum = 0.0;
                for (auto v : p.boxBuf) p.boxSum += v;
            }
            const auto gain = juce::jmin (1.0f, (float) (p.boxSum * invL));
            minGain = juce::jmin (minGain, gain);

            // 5. delay audio by L and apply gain (final clamp guards against rounding)
            p.delay[(size_t) delayPos] = block.getSample (ch, i);
            block.setSample (ch, i, juce::jlimit (-ceiling, ceiling, p.delay[(size_t) readPos] * gain));
        }

        boxPos = (boxPos + 1) % lookahead;
        delayPos = readPos;
        ++sampleIndex;
    }

    if (minGain < minGainSinceRead.load())
        minGainSinceRead = minGain;
}
} // namespace xalza
