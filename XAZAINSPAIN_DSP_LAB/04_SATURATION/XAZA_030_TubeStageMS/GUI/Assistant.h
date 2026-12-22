// The job of this plug-in: WARM CENTRE, CLEAN SIDES. Listens, rehearses with its own engine, sets the controls. See 00_CORE/ui/XazaAssist.h.
#pragma once
#include "XazaAssist.h"

namespace xazaui
{
struct Assistant
{
    static constexpr Job job { "WARM CENTRE, CLEAN SIDES", "Warms voice, kick and bass in the middle and leaves the width of the mix clear.", "Play the full mix.", 8.0 };

    template <class Rehearsal> static juce::String solve (Rehearsal& r)
    {
        using namespace xaza::ear; using juce::String;
        const auto dry = r.excerpt(); r.set ("mode", 1); r.set ("mixMid", 100); r.set ("mixSide", 0); r.set ("pentode", 0); r.set ("bias", 45); r.set ("output", 0); const auto mid = dry.mid();
        const double is = r.search ("triode", 0.0, 24.0, -28.0, [&] (const Sound& s) { return added (mid, s.mid()); });
        const double side = width (dry) > -40.0 ? added (dry.side(), r.render().side()) : -100.0; r.match();
        return "Triode " + r.text ("triode") + " adds warmth " + dbText (-is, 0) + " below the centre" + (side > -100.0 ? "; the sides stay " + String (side < -60.0 ? "clean" : "nearly clean") : String ("; this track is mono, so all of it is centre")) + ". Output " + signedText (r.get ("output")) + " for equal loudness.";
    }
};
} // namespace xazaui
