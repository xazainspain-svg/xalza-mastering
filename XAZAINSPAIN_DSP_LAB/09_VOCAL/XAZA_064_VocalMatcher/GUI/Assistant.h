// The job of this plug-in: SET UP THE DOUBLE. Listens, rehearses with its own engine, sets the controls. See 00_CORE/ui/XazaAssist.h.
#pragma once
#include "XazaAssist.h"
#include "XazaVisual.h"

namespace xazaui
{
struct Assistant
{
    static constexpr Job job { "SET UP THE DOUBLE", "Compares timing, tuning and level of a double with the lead and sets how much of each to copy.", "Send the lead to the sidechain and play both.", 12.0, true };

    template <class Rehearsal> static juce::String solve (Rehearsal& r)
    {
        using namespace xaza::ear; using juce::String;
        const auto t = lags (r.in, r.side); if (t.size() < 2) return "I cannot find the same phrase in both tracks. Check that they sing the same words at the same time.";
        std::vector<double> size, cents, level; for (double v : t) size.push_back (std::abs (v)); const double most = percentile (size, 0.95), late = percentile (t, 0.5);
        auto window = [&] (const Sound& s, double at) { std::vector<float> x; const int k = std::max (1, (int) (s.rate / 12000.0)); for (int i = (int) (at * s.rate), c = 0; c < 1024 && i + k < s.size() && i >= 0; ++c, i += k) { float v = 0; for (int j = 0; j < k; ++j) v += s.ch[0][(size_t) (i + j)] + s.ch[1][(size_t) (i + j)]; x.push_back (v / (float) (2 * k)); } return x; };
        const double pr = r.in.rate / std::max (1, (int) (r.in.rate / 12000.0));
        for (double at = 0.6; at < r.in.seconds() - 0.7; at += 0.08) { const auto a = window (r.in, at + late * 0.001), b = window (r.side, at); if (a.size() < 1024 || b.size() < 1024) continue; const double p = pitchOf (a, pr), q = pitchOf (b, pr); if (p > 0.0 && q > 0.0) { double c = 1200.0 * std::log2 (p / q); c -= 1200.0 * std::round (c / 1200.0); cents.push_back (std::abs (c)); double e = 0, g = 0; for (float v : a) e += v * v; for (float v : b) g += v * v; level.push_back (db (e) - db (g)); } }
        const double off = percentile (cents, 0.5), uneven = percentile (level, 0.85) - percentile (level, 0.15); r.set ("maxShift", most < 95.0 ? 0 : most < 200.0 ? 1 : 2); r.set ("amount", 100);
        r.set ("pitch", off > 25.0 ? 100 : 70); r.set ("detail", off > 60.0 ? 70 : 40); r.set ("level", std::clamp (uneven * 12.0, 20.0, 90.0));
        return "Against the lead, your double is up to " + msText (most) + " off, " + (cents.empty() ? String ("its tuning is unclear") : num (off, 0) + " cents out of tune") + " and its level wanders " + dbText (uneven) + ". Pitch " + r.text ("pitch") + ", level " + r.text ("level") + ". Now turn CAPTURE on and play the phrase once.";
    }
};
} // namespace xazaui
