// The job of this plug-in: FRAME THE SOUND. Listens, rehearses with its own engine, sets the controls. See 00_CORE/ui/XazaAssist.h.
#pragma once
#include "XazaAssist.h"

namespace xazaui
{
struct Assistant
{
    static constexpr Job job { "FRAME THE SOUND", "Cuts below and above the range the sound really uses, so it leaves room for the others.", "Play the track on its own.", 8.0 };

    template <class Rehearsal> static juce::String solve (Rehearsal& r)
    {
        using namespace xaza::ear; using juce::String;
        const auto sp = spectrum (r.in, 14); double top = -200.0; std::vector<std::pair<double, double>> v;
        for (double f = 20.0; f < 19000.0; f *= 1.2599) { v.push_back ({ f, sp.around (f) }); top = std::max (top, v.back().second); }
        double lo = 20.0, hi = 19000.0; for (size_t i = 0; i + 1 < v.size(); ++i) if (v[i].second > top - 22.0 && v[i + 1].second > top - 24.0) { lo = v[i].first; break; }
        for (size_t i = v.size() - 1; i > 0; --i) if (v[i].second > top - 48.0) { hi = v[i].first; break; }
        const bool sharp = punch (r.in) > 9.0; lo = std::clamp (lo / 1.35, 15.0, 400.0); hi = std::min (20000.0, hi * 1.5);
        r.set ("b1Type", 3); r.set ("b1Freq", lo); r.set ("b1Order", 2); r.set ("b1Proto", sharp ? 1 : 0); r.set ("b1Route", 0); r.set ("b1On", 1);
        const bool ceiling = hi < 17000.0; if (ceiling) { r.set ("b8Type", 4); r.set ("b8Freq", hi); r.set ("b8Order", 1); r.set ("b8Proto", sharp ? 1 : 0); r.set ("b8Route", 0); }
        r.set ("b8On", ceiling ? 1 : 0);
        const double change = loudness (r.render()) - loudness (r.excerpt());
        return "This sound lives " + (ceiling ? "between " + hzText (lo) + " and " + hzText (hi) : "above " + hzText (lo)) + ". " + (sharp ? "Bessel filters, because it has sharp hits" : "Butterworth filters, flat inside the frame") + ". Loudness " + signedText (change) + ".";
    }
};
} // namespace xazaui
