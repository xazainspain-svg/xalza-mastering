// The job of this plug-in: CLUB LOUD. Listens, rehearses with its own engine, sets the controls. See 00_CORE/ui/XazaAssist.h.
#pragma once
#include "XazaAssist.h"

namespace xazaui
{
struct Assistant
{
    static constexpr Job job { "CLUB LOUD", "Goes to -8 LUFS and picks the mode that keeps the kick alive at that level.", "Play the drop or the chorus.", 8.0 };

    template <class Rehearsal> static juce::String solve (Rehearsal& r)
    {
        using namespace xaza::ear; using juce::String;
        const auto dry = r.excerpt(); const double was = loudness (dry), hit = punch (dry), bpm = tempo (r.in); r.set ("isp", 1); r.set ("ceiling", -0.5);
        if (bpm > 0.0) r.set ("release", std::clamp (15000.0 / bpm, 40.0, 250.0)); double at[4] {}, got[4] {}, loss[4] {};
        const int best = r.choose ("mode", 4, [&] (int i) { got[i] = r.search ("input", 0.0, 24.0, -8.0, [] (const Sound& s) { return loudness (s); }, 5); at[i] = r.get ("input"); const auto s = r.render(); loss[i] = hit - punch (s); return loss[i] + 0.3 * std::max (0.0, added (dry, s) + 35.0) + 4.0 * std::abs (got[i] + 8.0); });
        r.set ("input", at[best]); const double tp = truePeak (r.render());
        return r.text ("mode") + " at " + String (got[best], 1) + " LUFS: the kick loses " + dbText (std::max (0.0, loss[best])) + ", the worst mode took " + dbText (std::max (0.0, *std::max_element (loss, loss + 4))) + ". Input " + signedText (at[best]) + " from " + String (was, 1) + " LUFS, true peak " + dbText (tp) + ".";
    }
};
} // namespace xazaui
