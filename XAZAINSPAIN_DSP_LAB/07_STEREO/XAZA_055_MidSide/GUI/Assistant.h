// The job of this plug-in: FIX THE STEREO. Listens, rehearses with its own engine, sets the controls. See 00_CORE/ui/XazaAssist.h.
#pragma once
#include "XazaAssist.h"

namespace xazaui
{
struct Assistant
{
    static constexpr Job job { "FIX THE STEREO", "Detects a flipped channel, a leaning image and bass that cancels, and repairs each one.", "Play the stereo track.", 8.0 };

    template <class Rehearsal> static juce::String solve (Rehearsal& r)
    {
        using namespace xaza::ear; using juce::String;
        String did; const auto dry = r.excerpt(); const double c = correlation (r.in); r.set ("mid", 0); r.set ("side", 0); r.set ("listen", 0); r.set ("inms", 0); r.set ("outms", 0);
        if (width (r.in) < -50.0) { r.set ("balance", 0); return "This track is mono, so there is no stereo to repair."; } const bool flipped = c < -0.45; r.set ("invl", 0); r.set ("invr", flipped ? 1 : 0);
        if (flipped) did << "The right channel was upside down (correlation " << String (c, 2) << "): polarity corrected. ";
        r.set ("balance", 0); auto lean = [] (const Sound& s) { return rms (s.left()) - rms (s.right()); }; const double was = lean (dry);
        if (std::abs (was) > 0.4) { const double is = r.search ("balance", -100.0, 100.0, 0.0, lean, 8); did << "The image leaned " << dbText (std::abs (was)) << (was > 0.0 ? " to the left" : " to the right") << ", now " << dbText (std::abs (is)) << ". "; }
        r.set ("monobass", 0); const double loss = monoLoss (band (r.render(), 25.0, 120.0));
        if (loss > 0.4 && spectrum (r.in).level (25.0, 120.0) > spectrum (r.in).total() - 25.0) { r.set ("monobass", 1); r.set ("monohz", 120); did << "The bass lost " << dbText (loss) << " in mono: it is mono below 120 Hz now."; }
        return did.isEmpty() ? "Polarity, balance and mono bass are fine (correlation " + String (c, 2) + ", " + dbText (std::abs (was)) + " of lean). Nothing to repair." : did.trim();
    }
};
} // namespace xazaui
