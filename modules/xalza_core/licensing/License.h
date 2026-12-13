#pragma once
// XAZA licensing: offline Ed25519-signed keys, one key unlocks the whole collection.
//
// Key text:  XAZA1-<base64url(payload JSON)>.<base64url(64-byte signature over the payload bytes)>
// Payload:   {"v":1,"prd":"XAZA-MX","name":"...","email":"...","order":"...","iat":<unix s>}
// Keys are issued by tools/license/xaza_license.py (or the sales webhook) with the private key;
// the plugins only hold the public key (XAZA_LICENSE_PUBKEY_HEX, set from CMake).
//
// Without a valid key the collection runs as a full trial for kTrialDays; after that the
// DemoGate mutes a short gap at a fixed interval and the editors show an "Activate" banner.

#include "Ed25519.h"

namespace xalza
{
struct LicenseInfo
{
    bool valid = false;
    juce::String name, email, order, product;
    juce::int64 issuedAt = 0;
    juce::String error;   // why a key was rejected (UI text)
};

class License
{
public:
    static constexpr int kTrialDays = 14;
    static constexpr const char* kProduct = "XAZA-MX";

    /** Parse and verify a key text (pure: no files touched). */
    static LicenseInfo verifyKey (const juce::String& keyText);
    static LicenseInfo verifyKey (const juce::String& keyText, const juce::String& publicKeyHex);

    bool isLicensed() const noexcept           { return licensed.load (std::memory_order_relaxed); }
    /** true while licensed or inside the trial; the DemoGate reads this on the audio thread. */
    bool isUnlocked() const noexcept           { return unlocked.load (std::memory_order_relaxed); }
    int trialDaysLeft() const noexcept         { return daysLeft.load (std::memory_order_relaxed); }
    LicenseInfo info() const;

    /** Message thread: verify, save to disk and unlock. Returns the parsed result. */
    LicenseInfo activate (const juce::String& keyText);
    /** Message thread: forget the stored key. */
    void deactivate();

    /** Listeners are called on the message thread after activate/deactivate. */
    juce::ChangeBroadcaster changes;

    static juce::File licenseFile();   // per user
    static juce::File machineLicenseFile();   // all users (written by an installer or admin)
    static juce::File trialFile();

    License();   // hold it with juce::SharedResourcePointer<License>: one instance per process

private:
    void reload();

    mutable juce::CriticalSection lock;
    LicenseInfo current;
    std::atomic<bool> licensed { false }, unlocked { true };
    std::atomic<int> daysLeft { kTrialDays };
};

/** Audio-thread helper: after the trial, mutes kGapSeconds every kPeriodSeconds with short fades. */
class DemoGate
{
public:
    static constexpr double kPeriodSeconds = 45.0, kGapSeconds = 1.0, kFadeSeconds = 0.02;

    void prepare (double sampleRate) noexcept
    {
        fs = sampleRate > 0 ? sampleRate : 48000.0;
        period = (juce::int64) (kPeriodSeconds * fs);
        gap = (juce::int64) (kGapSeconds * fs);
        fade = juce::jmax ((juce::int64) 1, (juce::int64) (kFadeSeconds * fs));
        pos = 0;
    }

    void process (juce::AudioBuffer<float>& buffer) noexcept
    {
       #if XAZA_LICENSE_GATE
        if (lic->isUnlocked() || period <= 0) { pos = 0; return; }
        const int n = buffer.getNumSamples();
        for (int i = 0; i < n; ++i)
        {
            const juce::int64 p = (pos + i) % period;
            const juce::int64 start = period - gap;   // gap sits at the end of each period
            if (p < start - fade) continue;
            float g;
            if (p < start)                g = (float) (start - p) / (float) fade;     // fade out
            else if (p >= period - fade)  g = (float) (p - (period - fade)) / (float) fade; // fade in
            else                          g = 0.0f;
            for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
                buffer.getWritePointer (ch)[i] *= g;
        }
        pos = (pos + n) % period;
       #else
        juce::ignoreUnused (buffer);
       #endif
    }

private:
    juce::SharedResourcePointer<License> lic;   // created with the processor, never on the audio thread
    double fs = 48000.0;
    juce::int64 period = 0, gap = 0, fade = 1, pos = 0;
};

/** Thin strip for the editors: trial/licensed status, click to activate. */
class LicenseBanner : public juce::Component, private juce::ChangeListener
{
public:
    LicenseBanner();
    ~LicenseBanner() override;
    void paint (juce::Graphics&) override;
    void mouseUp (const juce::MouseEvent&) override;
    /** Banner height to reserve; 0 once licensed (the editor may then hide it). */
    int preferredHeight() const;
    std::function<void()> onLayoutChange;

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void openActivation();
    juce::SharedResourcePointer<License> lic;
};
} // namespace xalza
