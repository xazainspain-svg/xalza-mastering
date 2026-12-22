// The job of this plug-in: HOW LOUD CAN IT GO?. Listens, rehearses with its own engine, sets the controls. See 00_CORE/ui/XazaAssist.h.
#pragma once
#include "XazaAssist.h"

namespace xazaui
{
struct Assistant
{
    static constexpr Job job { "HOW LOUD CAN IT GO?", "Turns the knob up until the first damage appears and stops right before it.", "Play the loudest part.", 8.0 };

    template <class Rehearsal> static juce::String solve (Rehearsal& r)
    {
        using namespace xaza::ear; using juce::String;
        const auto dry = r.excerpt(); const double was = loudness (dry), hit = punch (dry); double lo = 0, hi = 100;
        auto damage = [&] (const Sound& s) { return std::max ({ (added (dry, s) + 24.0) / 6.0, (hit - punch (s) - 2.0) / 2.0 }); };
        r.set ("loudness", 0); const double start = damage (r.render()); r.set ("loudness", 100);
        if (damage (r.render()) > 0.0) for (int i = 0; i < 7; ++i) { const double m = 0.5 * (lo + hi); r.set ("loudness", m); if (damage (r.render()) > std::max (0.0, start)) hi = m; else lo = m; } else lo = 100;
        r.set ("loudness", lo); const auto out = r.render(); const double is = loudness (out);
        return "Loudness " + r.text ("loudness") + " is the clean limit in " + r.text ("style") + ": " + String (was, 1) + " -> " + String (is, 1) + " LUFS. " + (lo > 99.0 ? String ("It still does not break; raise the track first if you want more.") : "Beyond that the hits lose more than 2 dB or the distortion comes within 24 dB of the music.");
    }
};
} // namespace xazaui
