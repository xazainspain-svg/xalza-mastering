// The job of this plug-in: DIAGNOSE THE RECORDING. Listens, rehearses with its own engine, sets the controls. See 00_CORE/ui/XazaAssist.h.
#pragma once
#include "XazaAssist.h"

namespace xazaui
{
struct Assistant
{
    static constexpr Job job { "DIAGNOSE THE RECORDING", "Looks for clipping, clicks, mains hum and noise and switches on only the repairs it needs.", "Play the take, with a pause in it.", 10.0 };

    template <class Rehearsal> static juce::String solve (Rehearsal& r)
    {
        using namespace xaza::ear; using juce::String;
        String found; std::vector<double> tops; int clicks = 0;
        for (const auto& c : r.in.ch) { int run = 0; float came = 0; for (size_t i = 2; i < c.size(); ++i) { if (std::abs (c[i]) > 0.1f && std::abs (c[i] - c[i - 1]) < 1.0e-4f) { if (run++ == 0) came = std::abs (c[i - 1] - c[i - 2]); } else { if (run >= 3 && came > 0.002f) tops.push_back (db ((double) c[i - 1] * c[i - 1])); run = 0; } } }
          // flat tops that the wave ran into
        const auto& w = r.in.ch[0];
        { double slow = 1.0e-4; int quiet = 0; for (size_t i = 2; i + 40 < w.size(); ++i) { const double d = std::abs (w[i] - 2.0 * w[i - 1] + w[i - 2]); if (d > 14.0 * slow && d > 0.01 && quiet <= 0) { double after = 0; for (size_t k = i + 12; k < i + 36; ++k) after = std::max (after, (double) std::abs (w[k] - 2.0f * w[k - 1] + w[k - 2])); if (after < d * 0.25) ++clicks; quiet = 480; } --quiet; slow += (d - slow) * 0.004; slow = std::max (slow, 1.0e-4); } }
        const auto sp = spectrum (r.in, 15);
        auto hum = [&] (double f) { double e = 0; for (int h = 1; h <= 4; ++h) { const double c = sp.level (f * h - 2.0, f * h + 2.0), n = 0.5 * (sp.level (f * h - 9.0, f * h - 5.0) + sp.level (f * h + 5.0, f * h + 9.0)); e += std::clamp (c - n, 0.0, 30.0); } return e / 4.0; };
        const double h50 = hum (50.0), h60 = hum (60.0), snr = percentile (frames (r.in, 30.0), 0.9) - std::max (-90.0, noiseFloor (r.in));
        const bool clip = tops.size() >= 6, click = clicks >= 2, mains = std::max (h50, h60) > 12.0, noise = snr > 14.0 && snr < 48.0 && noiseFloor (r.in) > -85.0; r.set ("declip", clip);
        if (clip) { r.set ("clipLevel", std::clamp (percentile (tops, 0.5) - 0.15, -12.0, 0.0)); found << (int) tops.size() / 2 << " clipped peaks at " << dbText (percentile (tops, 0.5)) << ", "; }
        r.set ("declick", click); if (click) found << clicks << " clicks, "; r.set ("dehum", mains);
        if (mains) { r.set ("humFreq", h60 > h50 ? 1 : 0); r.set ("humHarm", 6); found << (h60 > h50 ? "60" : "50") << " Hz hum, "; } r.set ("denoise", noise);
        if (noise) { r.set ("noiseMode", 1); r.set ("reduction", std::clamp (56.0 - snr, 6.0, 18.0)); found << "noise only " << dbText (snr, 0) << " below the voice, "; }
        r.set ("learn", 0); if (found.isEmpty()) return "A clean recording: no clipping, clicks or hum, and the noise lies " + dbText (snr, 0) + " below the signal. All repairs stay off.";
        return "Found: " + found.dropLastCharacters (2) + ". Only the repairs for that are on" + (clip ? ". Lower the output a little: rebuilt peaks rise above the old ceiling." : ".");
    }
};
} // namespace xazaui
