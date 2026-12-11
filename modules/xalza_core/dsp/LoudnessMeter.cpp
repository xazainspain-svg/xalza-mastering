namespace xalza
{
double LoudnessMeter::toLufs (double meanSquare) noexcept
{
    return meanSquare > 1.0e-12 ? -0.691 + 10.0 * std::log10 (meanSquare) : (double) silence;
}

void LoudnessMeter::Histogram::add (double meanSquare)
{
    const auto l = toLufs (meanSquare);
    if (l < minLufs)
        return;
    const auto bin = juce::jlimit (0, numBins - 1, (int) ((l - minLufs) / binWidth));
    ++counts[(size_t) bin];
    energy[(size_t) bin] += meanSquare;
}

double LoudnessMeter::Histogram::gatedMean (double gateLufs, uint64_t& countOut) const
{
    const auto firstBin = juce::jlimit (0, numBins, (int) std::ceil ((gateLufs - minLufs) / binWidth));
    double sum = 0.0;
    countOut = 0;
    for (int i = firstBin; i < numBins; ++i)
    {
        sum += energy[(size_t) i];
        countOut += counts[(size_t) i];
    }
    return countOut > 0 ? sum / (double) countOut : 0.0;
}

void LoudnessMeter::prepare (double sampleRate, int numChannels)
{
    // K-weighting coefficients derived for any sample rate (same formulation as libebur128)
    std::array<Biquad, 2> k;
    {
        const double f0 = 1681.974450955533, G = 3.999843853973347, Q = 0.7071752369554196;
        const double K = std::tan (juce::MathConstants<double>::pi * f0 / sampleRate);
        const double Vh = std::pow (10.0, G / 20.0), Vb = std::pow (Vh, 0.4996667741545416);
        const double a0 = 1.0 + K / Q + K * K;
        k[0].b0 = (Vh + Vb * K / Q + K * K) / a0;
        k[0].b1 = 2.0 * (K * K - Vh) / a0;
        k[0].b2 = (Vh - Vb * K / Q + K * K) / a0;
        k[0].a1 = 2.0 * (K * K - 1.0) / a0;
        k[0].a2 = (1.0 - K / Q + K * K) / a0;
    }
    {
        const double f0 = 38.13547087602444, Q = 0.5003270373238773;
        const double K = std::tan (juce::MathConstants<double>::pi * f0 / sampleRate);
        const double a0 = 1.0 + K / Q + K * K;
        k[1].b0 = 1.0; k[1].b1 = -2.0; k[1].b2 = 1.0;
        k[1].a1 = 2.0 * (K * K - 1.0) / a0;
        k[1].a2 = (1.0 - K / Q + K * K) / a0;
    }
    filters.assign ((size_t) numChannels, k);
    subBlockSize = juce::jmax (1, (int) std::round (sampleRate * 0.1));
    reset();
}

void LoudnessMeter::reset()
{
    for (auto& ch : filters)
        for (auto& f : ch)
            f.z1 = f.z2 = 0.0;
    subBlockPos = 0;
    subBlockSum = 0.0;
    ring.fill (0.0);
    ringPos = ringFilled = 0;
    integratedHist.clear();
    rangeHist.clear();
    momentary = shortTerm = integrated = silence;
    range = 0.0f;
}

void LoudnessMeter::process (const juce::AudioBuffer<float>& buffer)
{
    const auto numChannels = juce::jmin (buffer.getNumChannels(), (int) filters.size());
    const auto numSamples = buffer.getNumSamples();
    int pos = 0;

    while (pos < numSamples)
    {
        const auto todo = juce::jmin (numSamples - pos, subBlockSize - subBlockPos);
        for (int ch = 0; ch < numChannels; ++ch)
        {
            auto& f = filters[(size_t) ch];
            const auto* data = buffer.getReadPointer (ch, pos);
            double sum = 0.0;
            for (int i = 0; i < todo; ++i)
            {
                const auto y = f[1].process (f[0].process ((double) data[i]));
                sum += y * y;
            }
            subBlockSum += sum;   // channel weight 1.0 (L/R/C)
        }
        pos += todo;
        subBlockPos += todo;
        if (subBlockPos == subBlockSize)
            finishSubBlock();
    }
}

void LoudnessMeter::finishSubBlock()
{
    ring[(size_t) ringPos] = subBlockSum / (double) subBlockSize;
    ringPos = (ringPos + 1) % ringSize;
    ringFilled = juce::jmin (ringFilled + 1, ringSize);
    subBlockPos = 0;
    subBlockSum = 0.0;

    auto meanOfLast = [this] (int n)
    {
        double s = 0.0;
        for (int i = 1; i <= n; ++i)
            s += ring[(size_t) ((ringPos - i + ringSize) % ringSize)];
        return s / (double) n;
    };

    if (ringFilled >= 4)
    {
        const auto m = meanOfLast (4);
        momentary = (float) toLufs (m);
        integratedHist.add (m);

        uint64_t n = 0;
        const auto absMean = integratedHist.gatedMean (-70.0, n);
        if (n > 0)
        {
            const auto relGate = toLufs (absMean) - 10.0;
            const auto gated = integratedHist.gatedMean (relGate, n);
            integrated = (float) toLufs (gated);
        }
    }

    if (ringFilled >= ringSize)
    {
        const auto s = meanOfLast (ringSize);
        shortTerm = (float) toLufs (s);
        rangeHist.add (s);

        uint64_t n = 0;
        const auto absMean = rangeHist.gatedMean (-70.0, n);
        if (n > 0)
        {
            const auto relGate = toLufs (absMean) - 20.0;
            const auto first = juce::jlimit (0, Histogram::numBins,
                                             (int) std::ceil ((relGate - Histogram::minLufs) / Histogram::binWidth));
            uint64_t total = 0;
            for (int i = first; i < Histogram::numBins; ++i)
                total += rangeHist.counts[(size_t) i];

            auto percentile = [&] (double p)
            {
                const auto target = (uint64_t) std::ceil (p * (double) total);
                uint64_t acc = 0;
                for (int i = first; i < Histogram::numBins; ++i)
                {
                    acc += rangeHist.counts[(size_t) i];
                    if (acc >= target && acc > 0)
                        return Histogram::minLufs + (i + 0.5) * Histogram::binWidth;
                }
                return Histogram::maxLufs;
            };
            range = total > 1 ? (float) (percentile (0.95) - percentile (0.10)) : 0.0f;
        }
    }
}
} // namespace xalza
