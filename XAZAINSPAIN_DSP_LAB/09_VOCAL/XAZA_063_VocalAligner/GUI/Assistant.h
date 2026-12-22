// The job of this plug-in: HOW FAR APART ARE THEY?. Listens, rehearses with its own engine, sets the controls. See 00_CORE/ui/XazaAssist.h.
#pragma once
#include "XazaAssist.h"

namespace xazaui
{
struct Assistant
{
    static constexpr Job job { "HOW FAR APART ARE THEY?", "Measures how late or early your take is against the guide and sets the search range for it.", "Send the guide to the sidechain and play both.", 12.0, true };

    template <class Rehearsal> static juce::String solve (Rehearsal& r)
    {
        using namespace xaza::ear; using juce::String;
        const auto t = lags (r.in, r.side); if (t.size() < 2) return "I cannot find the same phrase in both tracks. Check that they sing the same words at the same time."; std::vector<double> size;
        for (double v : t) size.push_back (std::abs (v)); const double most = percentile (size, 0.95), mean = percentile (t, 0.5), moves = percentile (t, 0.9) - percentile (t, 0.1);
        r.set ("maxShift", most < 95.0 ? 0 : most < 200.0 ? 1 : 2); r.set ("amount", 100); r.set ("smoothing", moves < 15.0 ? 60 : moves < 50.0 ? 25 : 12);
        return "Your take is " + msText (std::abs (mean)) + (mean > 2.0 ? " late" : mean < -2.0 ? " early" : " off") + " as a rule and up to " + msText (most) + " at worst. Search range " + r.text ("maxShift") + ". Now turn CAPTURE on and play the phrase once.";
    }
};
} // namespace xazaui
