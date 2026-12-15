#pragma once
#include <JuceHeader.h>

namespace xalza
{
/** Zero-latency chain of EQ bands (stereo route) built on EqEngine::design: a changed band ramps
    its coefficients per sample across the sub-block, like the XAZA EQ8. */
template <int N>
struct BandChain
{
    std::array<EqEngine::Band, N> bands {}, cache {};
    std::array<std::array<Biquad, EqEngine::maxSections>, N> filters;
    double fs = 48000.0;

    void prepare (double sr) { fs = sr; reset(); }
    void reset() { for (auto& b : filters) for (auto& f : b) f.reset(); cache = {}; }

    void process (juce::AudioBuffer<float>& buffer) noexcept
    {
        const int ch = juce::jmin (2, buffer.getNumChannels()), n = buffer.getNumSamples();
        for (int bi = 0; bi < N; ++bi)
        {
            const auto& b = bands[(size_t) bi];
            if (! b.on) continue;
            std::array<BiquadCoeffs, EqEngine::maxSections> sec, from;
            const int ns = EqEngine::design (b, fs, sec);
            auto& c0 = cache[(size_t) bi];
            const bool changed = ! (c0 == b);
            const bool ramp = changed && c0.on && c0.shape == b.shape && c0.slope == b.slope;
            if (changed)
            {
                for (int s = 0; s < ns; ++s) { from[(size_t) s] = filters[(size_t) bi][(size_t) s].coeffs(); filters[(size_t) bi][(size_t) s].setCoeffs (sec[(size_t) s]); }
                c0 = b;
            }
            for (int c = 0; c < ch; ++c)
            {
                auto* d = buffer.getWritePointer (c);
                for (int s = 0; s < ns; ++s)
                {
                    auto& f = filters[(size_t) bi][(size_t) s];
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
        }
    }

    double responseDb (double hz) const
    {
        double db = 0.0;
        for (auto& b : bands) db += EqEngine::bandDb (b, hz, fs, false);
        return db;
    }
};
} // namespace xalza
