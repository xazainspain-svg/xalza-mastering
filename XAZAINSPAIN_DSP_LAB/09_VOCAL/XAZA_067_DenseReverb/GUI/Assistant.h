// The job of this plug-in: KEEP THE WORDS CLEAR. Listens, rehearses with its own engine, sets the controls. See 00_CORE/ui/XazaAssist.h.
#pragma once
#include "XazaAssist.h"

namespace xazaui
{
struct Assistant
{
    static constexpr Job job { "KEEP THE WORDS CLEAR", "Puts a voice in a space and stops the reverb before it covers the syllables.", "Play a verse of the voice.", 10.0 };

    template <class Rehearsal> static juce::String solve (Rehearsal& r)
    {
        using namespace xaza::ear; using juce::String;
        const auto dry = r.excerpt(); const auto h = hits (r.in, 7.0); const double gap = h.size() > 2 ? std::clamp (gapBetween (h), 0.12, 0.8) : 0.3; r.set ("predelay", std::clamp (gap * 110.0, 15.0, 60.0));
        r.set ("decay", std::clamp (gap * 5.0, 0.8, 2.6)); r.set ("early", 45); r.set ("late", 80); r.set ("lowMult", 0.7); r.set ("output", 0);
        const auto own = frames (dry, 30.0); const double line = percentile (own, 0.3);
        auto pauses = [&] (const Sound& s) { const auto e = frames (s, 30.0); double p = 0; int n = 0; for (size_t i = 0; i < e.size(); ++i) if (own[i] <= line) { p += std::pow (10.0, e[i] / 10.0); ++n; } return std::max (-60.0, db (p / std::max (1, n))) - percentile (e, 0.9); };
        const double was = pauses (dry); const double is = r.search ("mix", 0.0, 60.0, std::max (was + 3.0, -20.0), pauses); r.match();
        return "Syllables every " + msText (gap * 1000.0) + ": pre-delay " + r.text ("predelay") + ", decay " + r.text ("decay") + ". Mix " + r.text ("mix") + " leaves the space " + dbText (-is, 0) + " under the words in the gaps" + (was > -55.0 ? " (dry: " + dbText (-was, 0) + ")" : String()) + ", so the text stays readable.";
    }
};
} // namespace xazaui
