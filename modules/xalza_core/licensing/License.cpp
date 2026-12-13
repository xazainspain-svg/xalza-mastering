#include "Ed25519.h"

#ifndef XAZA_LICENSE_PUBKEY_HEX
 // Development key (its private half is kept outside the repo, never ship it). Release builds pass the production key from CMake.
 #define XAZA_LICENSE_PUBKEY_HEX "6865d9522972ef0670e171c0b65dbc4e67844db16a100a9495e7aa9c2d41bf24"
#endif
#ifndef XAZA_STORE_URL
 #define XAZA_STORE_URL "https://xaza.audio"
#endif

namespace xalza
{
namespace
{
bool base64UrlDecode (juce::String s, juce::MemoryBlock& out)
{
    s = s.replaceCharacter ('-', '+').replaceCharacter ('_', '/');
    while (s.length() % 4 != 0) s << "=";
    out.reset();
    juce::MemoryOutputStream mo (out, false);
    return juce::Base64::convertFromBase64 (mo, s);
}

bool hexToBytes (const juce::String& hex, uint8_t* out, int n)
{
    if (hex.length() != n * 2 || ! hex.containsOnly ("0123456789abcdefABCDEF")) return false;
    for (int i = 0; i < n; ++i) out[i] = (uint8_t) hex.substring (i * 2, i * 2 + 2).getHexValue32();
    return true;
}

juce::File xazaFolder (juce::File::SpecialLocationType where)
{
   #if JUCE_MAC
    return juce::File::getSpecialLocation (where).getChildFile ("Application Support/XAZA");
   #else
    return juce::File::getSpecialLocation (where).getChildFile ("XAZA");
   #endif
}
} // namespace

LicenseInfo License::verifyKey (const juce::String& keyText)
{
    return verifyKey (keyText, XAZA_LICENSE_PUBKEY_HEX);
}

LicenseInfo License::verifyKey (const juce::String& keyText, const juce::String& publicKeyHex)
{
    LicenseInfo r;
    const auto key = keyText.removeCharacters (" \t\r\n");
    if (! key.startsWith ("XAZA1-") || ! key.containsChar ('.'))
        { r.error = "Not a XAZA licence key"; return r; }

    const auto body = key.substring (6);
    juce::MemoryBlock payload, sig;
    if (! base64UrlDecode (body.upToFirstOccurrenceOf (".", false, false), payload)
        || ! base64UrlDecode (body.fromFirstOccurrenceOf (".", false, false), sig)
        || sig.getSize() != 64 || payload.getSize() == 0 || payload.getSize() > 4096)
        { r.error = "The key is damaged (copy it again, complete)"; return r; }

    uint8_t pk[32];
    if (! hexToBytes (publicKeyHex, pk, 32))
        { r.error = "This build has no licence key configured"; return r; }

    if (! licensing::ed25519Verify ((const uint8_t*) sig.getData(), pk,
                                    (const uint8_t*) payload.getData(), payload.getSize()))
        { r.error = "Invalid key"; return r; }

    const auto json = juce::JSON::parse (payload.toString());
    if (! json.isObject() || (int) json.getProperty ("v", 0) != 1)
        { r.error = "Unsupported key version"; return r; }

    r.product = json.getProperty ("prd", {}).toString();
    if (r.product != kProduct)
        { r.error = "This key is for another product"; return r; }

    r.name     = json.getProperty ("name", {}).toString();
    r.email    = json.getProperty ("email", {}).toString();
    r.order    = json.getProperty ("order", {}).toString();
    r.issuedAt = (juce::int64) json.getProperty ("iat", 0);
    r.valid = true;
    return r;
}

juce::File License::licenseFile()        { return xazaFolder (juce::File::userApplicationDataDirectory).getChildFile ("license.key"); }
juce::File License::machineLicenseFile() { return xazaFolder (juce::File::commonApplicationDataDirectory).getChildFile ("license.key"); }
juce::File License::trialFile()          { return xazaFolder (juce::File::userApplicationDataDirectory).getChildFile ("trial.dat"); }

License::License() { reload(); }

LicenseInfo License::info() const
{
    const juce::ScopedLock sl (lock);
    return current;
}

void License::reload()
{
    LicenseInfo found;
    for (auto f : { licenseFile(), machineLicenseFile() })
        if (f.existsAsFile())
        {
            found = verifyKey (f.loadFileAsString());
            if (found.valid) break;
        }

    // trial clock: first run is stamped once; a clock set back before the stamp ends the trial
    const auto now = juce::Time::currentTimeMillis() / 1000;
    auto tf = trialFile();
    juce::int64 start = 0;
    if (tf.existsAsFile())
        start = tf.loadFileAsString().trim().getLargeIntValue();
    else if (tf.getParentDirectory().createDirectory() && tf.replaceWithText (juce::String (now)))
        start = now;

    int left = 0;
    if (start > 0 && now >= start)
        left = juce::jmax (0, kTrialDays - (int) ((now - start) / 86400));

    {
        const juce::ScopedLock sl (lock);
        current = found;
    }
    licensed = found.valid;
    daysLeft = left;
    unlocked = found.valid || left > 0;
}

LicenseInfo License::activate (const juce::String& keyText)
{
    auto r = verifyKey (keyText);
    if (r.valid)
    {
        auto f = licenseFile();
        f.getParentDirectory().createDirectory();
        if (! f.replaceWithText (keyText.removeCharacters (" \t\r\n")))
        {
            r.valid = false;
            r.error = "Could not save the key to " + f.getFullPathName();
            return r;
        }
        reload();
        changes.sendChangeMessage();
    }
    return r;
}

void License::deactivate()
{
    licenseFile().deleteFile();
    reload();
    changes.sendChangeMessage();
}

//==============================================================================
namespace
{
class ActivationPanel : public juce::Component
{
public:
    ActivationPanel()
    {
        title.setText ("Activate XAZA", juce::dontSendNotification);
        title.setFont (juce::FontOptions (17.0f, juce::Font::bold));
        addAndMakeVisible (title);

        keyBox.setMultiLine (true, true);
        keyBox.setReturnKeyStartsNewLine (false);
        keyBox.setTextToShowWhenEmpty ("Paste your licence key (XAZA1-...)", juce::Colours::grey);
        keyBox.onReturnKey = [this] { doActivate(); };
        addAndMakeVisible (keyBox);

        activateButton.onClick = [this] { doActivate(); };
        addAndMakeVisible (activateButton);
        buyButton.onClick = [] { juce::URL (XAZA_STORE_URL).launchInDefaultBrowser(); };
        addAndMakeVisible (buyButton);

        status.setJustificationType (juce::Justification::topLeft);
        addAndMakeVisible (status);
        refresh();
        setSize (420, 230);
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (14);
        title.setBounds (r.removeFromTop (26));
        r.removeFromTop (6);
        keyBox.setBounds (r.removeFromTop (80));
        r.removeFromTop (8);
        auto row = r.removeFromTop (28);
        activateButton.setBounds (row.removeFromLeft (110));
        row.removeFromLeft (8);
        buyButton.setBounds (row.removeFromLeft (110));
        r.removeFromTop (8);
        status.setBounds (r);
    }

private:
    void refresh()
    {
        if (lic->isLicensed())
        {
            const auto i = lic->info();
            status.setText ("Licensed to " + i.name + (i.email.isNotEmpty() ? " <" + i.email + ">" : juce::String()),
                            juce::dontSendNotification);
        }
        else if (lic->trialDaysLeft() > 0)
            status.setText ("Trial: " + juce::String (lic->trialDaysLeft()) + " days left, full features.", juce::dontSendNotification);
        else
            status.setText ("Trial ended: audio drops out briefly every "
                            + juce::String ((int) DemoGate::kPeriodSeconds) + " s until activated.", juce::dontSendNotification);
    }

    void doActivate()
    {
        const auto r = lic->activate (keyBox.getText());
        if (r.valid) { keyBox.clear(); refresh(); }
        else status.setText (r.error, juce::dontSendNotification);
    }

    juce::SharedResourcePointer<License> lic;
    juce::Label title, status;
    juce::TextEditor keyBox;
    juce::TextButton activateButton { "Activate" }, buyButton { "Buy licence" };
};
} // namespace

LicenseBanner::LicenseBanner()
{
    lic->changes.addChangeListener (this);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

LicenseBanner::~LicenseBanner() { lic->changes.removeChangeListener (this); }

int LicenseBanner::preferredHeight() const { return lic->isLicensed() ? 0 : 22; }

void LicenseBanner::paint (juce::Graphics& g)
{
    if (lic->isLicensed()) return;
    const bool expired = ! lic->isUnlocked();
    g.setColour (expired ? juce::Colour (0xffb3261e) : juce::Colour (0xff2a2f36));
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 4.0f);
    g.setColour (juce::Colours::white.withAlpha (0.92f));
    g.setFont (juce::FontOptions (12.5f));
    const auto text = expired ? juce::String ("XAZA trial ended. Click to activate your licence.")
                              : "XAZA trial: " + juce::String (lic->trialDaysLeft()) + " days left. Click to activate.";
    g.drawFittedText (text, getLocalBounds().reduced (8, 0), juce::Justification::centred, 1);
}

void LicenseBanner::mouseUp (const juce::MouseEvent&) { openActivation(); }

void LicenseBanner::openActivation()
{
    auto* top = getTopLevelComponent();
    juce::CallOutBox::launchAsynchronously (std::make_unique<ActivationPanel>(),
                                            top->getLocalArea (this, getLocalBounds()), top);
}

void LicenseBanner::changeListenerCallback (juce::ChangeBroadcaster*)
{
    repaint();
    if (onLayoutChange) onLayoutChange();
}
} // namespace xalza
