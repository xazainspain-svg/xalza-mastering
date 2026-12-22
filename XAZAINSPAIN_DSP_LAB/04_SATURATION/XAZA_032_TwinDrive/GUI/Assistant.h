// The job of this plug-in: EVEN OR ODD?. Listens, rehearses with its own engine, sets the controls. See 00_CORE/ui/XazaAssist.h.
#pragma once
#include "XazaAssist.h"

namespace xazaui
{
struct Assistant
{
    static constexpr Job job { "EVEN OR ODD?", "Even harmonics thicken notes, odd ones sharpen hits. It listens and picks the engine.", "Play the track on its own.", 6.0 };

    template <class Rehearsal> static juce::String solve (Rehearsal& r)
    {
        using namespace xaza::ear; using juce::String;
        r.useShortPassage (2.5); const auto k = kind (r.in); const bool drums = k == Kind::Drums; const String on (drums ? "odd" : "even"), off (drums ? "even" : "odd"); r.set (on + "Mix", 0);
        r.set (off + "Mix", 0); r.set ("output", 0); r.set (on + "Focus", k == Kind::Bass ? 0 : 1); const auto base = r.render(); r.set (on + "Mix", 60);
        const double is = r.search (on, -12.0, 24.0, -26.0, [&] (const Sound& s) { return added (base, s); }); r.match();
        return "I hear " + String (kindName (k)) + ": " + (drums ? "odd harmonics, for edge on the hits" : "even harmonics, an octave above the notes") + ". Drive " + r.text (on) + " puts them " + dbText (-is, 0) + " under the sound, at the same loudness.";
    }
};
} // namespace xazaui
