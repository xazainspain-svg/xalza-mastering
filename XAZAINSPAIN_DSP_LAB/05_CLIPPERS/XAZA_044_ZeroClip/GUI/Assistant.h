// The job of this plug-in: RECORD HOT, NO OVERS. Listens, rehearses with its own engine, sets the controls. See 00_CORE/ui/XazaAssist.h.
#pragma once
#include "XazaAssist.h"

namespace xazaui
{
struct Assistant
{
    static constexpr Job job { "RECORD HOT, NO OVERS", "Sets level and ceiling for recording: zero latency, and no peak ever passes.", "Sing or play your loudest part.", 8.0 };

    template <class Rehearsal> static juce::String solve (Rehearsal& r)
    {
        using namespace xaza::ear; using juce::String;
        const double p = peak (r.in); const auto k = kind (r.in); const double over = k == Kind::Drums ? 2.5 : 1.0; r.set ("os", 0); r.set ("shape", k == Kind::Drums ? 0 : 1); r.set ("ceiling", -1.0);
        r.set ("match", 0); r.set ("mix", 100); r.set ("output", 0); r.set ("input", -1.0 + over - p); const auto out = r.render();
        return "Your loudest moment was " + dbText (p) + ". Input " + signedText (r.get ("input")) + " brings it to the ceiling at -1 dB, where only the last " + dbText (std::max (0.0, p + r.get ("input") + 1.0)) + " are rounded" + (p > -1.0 + over ? ". Turn the microphone preamp down " + dbText (p + 1.0 - over) + ": it arrives too hot." : String (". Peak now ") + dbText (peak (out)) + ", latency zero.");
    }
};
} // namespace xazaui
