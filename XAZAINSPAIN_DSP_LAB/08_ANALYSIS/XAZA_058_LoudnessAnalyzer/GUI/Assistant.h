// The job of this plug-in: WILL IT BE TURNED DOWN?. Listens, rehearses with its own engine, sets the controls. See 00_CORE/ui/XazaAssist.h.
#pragma once
#include "XazaAssist.h"

namespace xazaui
{
struct Assistant
{
    static constexpr Job job { "WILL IT BE TURNED DOWN?", "Tells you what each platform will do to this master and selects the strictest one it fails.", "Play the loudest minute; it listens for 20 seconds.", 20.0 };

    template <class Rehearsal> static juce::String solve (Rehearsal& r)
    {
        using namespace xaza::ear; using juce::String;
        const double l = loudness (r.in), tp = truePeak (r.in); String down, over; int pick = -1;
        for (int i = 0; i < 6; ++i) { const auto& t = xaza::lufs::targets[(size_t) i]; if (l > t.lufs + 0.3) { down << (down.isEmpty() ? "" : ", ") << t.name << " " << String (t.lufs - l, 1); if (pick < 0 || t.lufs < xaza::lufs::targets[(size_t) pick].lufs) pick = i; } if (tp > t.truePeakDb + 0.05 && over.isEmpty()) over = " True peak " + dbText (tp) + " is over their limit: lower the ceiling."; }
        r.set ("target", pick >= 0 ? pick : 0);
        return String (l, 1) + " LUFS in this passage. " + (down.isEmpty() ? "At or under the level of every service" + String (l < -14.3 ? "; Spotify plays it " + dbText (-14.0 - l) + " under its norm." : ": nobody turns it down.") : "With normalisation on, turned down (dB): " + down + ".") + over;
    }
};
} // namespace xazaui
