#if JUCE_MAC || JUCE_LINUX || JUCE_BSD
 #include <sys/stat.h>
 #include <unistd.h>
#elif JUCE_WINDOWS
 #include <process.h>
#endif
#include <random>

namespace xalza
{
namespace
{
constexpr int protocolVersion = 1;
constexpr size_t maxLineBytes = 4u << 20;
constexpr int fftOrder = 14, fftSize = 1 << fftOrder;   // 0.34 s at 48 kHz, 2.9 Hz bins

juce::String randomToken()
{
    std::random_device rd;   // OS entropy source
    juce::String s;
    for (int i = 0; i < 4; ++i)
        s << juce::String::toHexString ((juce::int64) rd()).paddedLeft ('0', 8);
    return s;
}

int processId()
{
   #if JUCE_WINDOWS
    return (int) _getpid();
   #else
    return (int) getpid();
   #endif
}

void restrictToUser (const juce::File& f, bool directory)
{
   #if JUCE_MAC || JUCE_LINUX || JUCE_BSD
    chmod (f.getFullPathName().toRawUTF8(), directory ? 0700 : 0600);
   #else
    juce::ignoreUnused (f, directory);   // Windows: the profile directory is already private to the user
   #endif
}

bool tokensMatch (const juce::String& a, const juce::String& b)
{
    const auto x = a.toStdString(), y = b.toStdString();
    if (x.size() != y.size() || x.empty()) return false;
    unsigned char diff = 0;
    for (size_t i = 0; i < x.size(); ++i) diff |= (unsigned char) (x[i] ^ y[i]);
    return diff == 0;
}

juce::var error (const juce::String& message)
{
    auto* o = new juce::DynamicObject();
    o->setProperty ("error", message);
    return juce::var (o);
}

juce::var object (std::initializer_list<std::pair<const char*, juce::var>> props)
{
    auto* o = new juce::DynamicObject();
    for (auto& p : props) o->setProperty (p.first, p.second);
    return juce::var (o);
}

double db (double power) { return power > 1.0e-20 ? 10.0 * std::log10 (power) : -200.0; }
} // namespace

ClaudeBridge::ClaudeBridge (Host h)
    : juce::Thread ("XAZA Claude Link"), host (std::move (h)), token (randomToken()),
      alive (std::make_shared<std::atomic<bool>> (true))
{
    jassert (host.processor != nullptr);
    if (host.tap != nullptr) host.tap->setEnabled (false);
    startThread (juce::Thread::Priority::background);
}

ClaudeBridge::~ClaudeBridge()
{
    *alive = false;   // pending message-thread jobs become no-ops
    stopThread (4000);
}

juce::File ClaudeBridge::baseDirectory()
{
    return juce::File::getSpecialLocation (juce::File::userHomeDirectory).getChildFile (".xaza/claude-link");
}

void ClaudeBridge::setTrackName (const juce::String& name)
{
    const juce::ScopedLock sl (trackLock);
    trackName = name;
    discoveryDirty = true;
}

bool ClaudeBridge::isEnabledByUser (bool& readOnly) const
{
    const auto f = baseDirectory().getChildFile ("enabled");
    if (! f.existsAsFile()) return false;
    readOnly = f.getSize() < 256 && f.loadFileAsString().containsIgnoreCase ("read-only");
    return true;
}

void ClaudeBridge::writeDiscovery()
{
    if (port.load() == 0) return;
    const auto dir = baseDirectory().getChildFile ("instances");
    if (! dir.createDirectory()) return;
    restrictToUser (dir.getParentDirectory(), true);
    restrictToUser (dir, true);
    if (discoveryFile == juce::File())
        discoveryFile = dir.getChildFile (juce::Uuid().toString() + ".json");

    juce::String track;
    {
        const juce::ScopedLock sl (trackLock);
        track = trackName;
    }
    auto* p = host.processor;
    const auto json = juce::JSON::toString (object ({
        { "protocol", protocolVersion },
        { "port", port.load() },
        { "token", token },
        { "plugin", p->getName() },
        { "track", track },
        { "format", juce::String (juce::AudioProcessor::getWrapperTypeDescription (p->wrapperType)) },
        { "pid", processId() },
        { "host", juce::PluginHostType().getHostDescription() } }));
    // write to a temp file, restrict it, then move into place: the token is never world-readable
    const auto tmp = dir.getChildFile (discoveryFile.getFileNameWithoutExtension() + ".tmp");
    tmp.replaceWithText ("");
    restrictToUser (tmp, false);
    if (tmp.replaceWithText (json) && tmp.moveFileTo (discoveryFile))
        restrictToUser (discoveryFile, false);
}

void ClaudeBridge::startListening()
{
    auto s = std::make_unique<juce::StreamingSocket>();
    if (! s->createListener (0, "127.0.0.1"))   // loopback only, ephemeral port
        return;
    port = s->getBoundPort();
    listener = std::move (s);
    if (host.tap != nullptr) host.tap->setEnabled (true);
    discoveryDirty = true;
}

void ClaudeBridge::stopListening()
{
    if (host.tap != nullptr) host.tap->setEnabled (false);
    if (listener != nullptr) listener->close();
    listener.reset();
    port = 0;
    if (discoveryFile != juce::File()) discoveryFile.deleteFile();
}

void ClaudeBridge::run()
{
    auto lastCheck = juce::Time::getMillisecondCounter() - 2000;
    bool enabled = false;
    while (! threadShouldExit())
    {
        const auto now = juce::Time::getMillisecondCounter();
        if (now - lastCheck >= 1000)
        {
            lastCheck = now;
            bool ro = false;
            enabled = isEnabledByUser (ro);
            readOnly = ro;
            if (enabled && listener == nullptr) startListening();
            if (! enabled && listener != nullptr) stopListening();
            if (listener != nullptr && discoveryDirty.exchange (false)) writeDiscovery();
        }
        if (listener == nullptr)
        {
            wait (250);
            continue;
        }
        if (listener->waitUntilReady (true, 250) == 1)
            if (std::unique_ptr<juce::StreamingSocket> client { listener->waitForNextConnection() })
                serve (*client);
    }
    stopListening();
}

void ClaudeBridge::serve (juce::StreamingSocket& client)
{
    std::string pending;
    char buf[8192];
    auto lastActivity = juce::Time::getMillisecondCounter();
    while (! threadShouldExit() && client.isConnected())
    {
        bool ro = false;
        if (! isEnabledByUser (ro)) return;   // switched off mid-session
        readOnly = ro;

        const auto ready = client.waitUntilReady (true, 200);
        if (ready < 0) return;
        if (ready == 0)
        {
            if (juce::Time::getMillisecondCounter() - lastActivity > 30000) return;   // idle client
            continue;
        }
        const auto n = client.read (buf, (int) sizeof (buf), false);
        if (n <= 0) return;
        lastActivity = juce::Time::getMillisecondCounter();
        pending.append (buf, (size_t) n);
        if (pending.size() > maxLineBytes) return;
        if (! pending.empty() && pending.front() != '{') return;   // not our protocol (e.g. a browser)

        for (auto nl = pending.find ('\n'); nl != std::string::npos; nl = pending.find ('\n'))
        {
            const auto line = juce::String::fromUTF8 (pending.data(), (int) nl);
            pending.erase (0, nl + 1);
            const auto reply = (handleLine (line) + "\n").toStdString();
            if (client.write (reply.data(), (int) reply.size()) != (int) reply.size()) return;
        }
    }
}

juce::String ClaudeBridge::handleLine (const juce::String& line)
{
    juce::var request;
    const auto parsed = juce::JSON::parse (line, request);
    juce::var id, result;
    if (parsed.failed() || ! request.isObject())
        result = error ("invalid JSON");
    else
    {
        id = request["id"];
        if (! tokensMatch (request["token"].toString(), token))
        {
            juce::Thread::sleep (200);   // slow down guessing
            result = error ("unauthorised");
        }
        else
            result = dispatch (request["method"].toString(), request["params"], readOnly.load());
    }

    auto* reply = new juce::DynamicObject();
    reply->setProperty ("id", id);
    if (result.isObject() && result.hasProperty ("error"))
        reply->setProperty ("error", result["error"]);
    else
        reply->setProperty ("result", result);
    return juce::JSON::toString (juce::var (reply), true);
}

juce::var ClaudeBridge::dispatch (const juce::String& method, const juce::var& params, bool ro)
{
    const auto write = [&] (std::function<juce::var()> fn)
    {
        return ro ? error ("Claude Link is read-only (see ~/.xaza/claude-link/enabled)") : onMessageThread (std::move (fn));
    };

    if (method == "info")         return info();
    if (method == "list_params")  return onMessageThread ([this] { return listParams(); });
    if (method == "get_params")   return onMessageThread ([this, params] { return getParams (params["ids"]); });
    if (method == "set_params")   return write ([this, params] { return setParams (params["values"]); });
    if (method == "get_meters")   return host.meters ? host.meters() : error ("this plugin has no meters");
    if (method == "reset_meters")
    {
        if (! host.resetMeters) return error ("this plugin cannot reset its meters");
        host.resetMeters();
        return object ({ { "ok", true } });
    }
    if (method == "get_spectrum") return spectrum (params);
    if (method == "get_state")
        return onMessageThread ([this]
        {
            juce::MemoryBlock mb;
            host.processor->getStateInformation (mb);
            return object ({ { "plugin", host.processor->getName() }, { "state", juce::Base64::toBase64 (mb.getData(), mb.getSize()) } });
        });
    if (method == "set_state")
        return write ([this, params]
        {
            juce::MemoryOutputStream decoded;
            if (! juce::Base64::convertFromBase64 (decoded, params["state"].toString()) || decoded.getDataSize() == 0)
                return error ("state is not valid base64");
            host.processor->setStateInformation (decoded.getData(), (int) decoded.getDataSize());
            return object ({ { "ok", true } });
        });
    if (method == "action")
    {
        const auto name = params["name"].toString();
        return write ([this, name, args = params["args"]]
        {
            const auto names = host.actions ? host.actions() : juce::StringArray();
            if (! names.contains (name) || ! host.runAction)
                return error ("unknown action '" + name + "'. Available: " + names.joinIntoString (", "));
            auto r = host.runAction (name, args);
            return r.isVoid() ? object ({ { "ok", true } }) : r;
        });
    }
    return error ("unknown method '" + method + "'");
}

juce::var ClaudeBridge::onMessageThread (std::function<juce::var()> fn, int timeoutMs)
{
    auto* mm = juce::MessageManager::getInstanceWithoutCreating();
    if (mm == nullptr) return error ("no message thread");
    if (mm->isThisTheMessageThread()) return fn();

    struct Job { juce::WaitableEvent done; juce::var result; };
    auto job = std::make_shared<Job>();
    auto flag = alive;
    if (! juce::MessageManager::callAsync ([job, flag, fn = std::move (fn)]
        {
            job->result = *flag ? fn() : error ("plugin is closing");
            job->done.signal();
        }))
        return error ("message thread unavailable");

    for (int waited = 0; waited < timeoutMs; waited += 50)
    {
        if (job->done.wait (50)) return job->result;
        if (threadShouldExit()) break;
    }
    return error ("timed out waiting for the plugin's message thread");
}

juce::var ClaudeBridge::info()
{
    const auto names = onMessageThread ([this]
    {
        juce::Array<juce::var> a;
        if (host.actions) for (auto& n : host.actions()) a.add (n);
        return juce::var (a);
    });
    auto* p = host.processor;
    juce::String track;
    {
        const juce::ScopedLock sl (trackLock);
        track = trackName;
    }
    const auto sr = p->getSampleRate();
    return object ({
        { "protocol", protocolVersion },
        { "plugin", p->getName() },
        { "track", track },
       #ifdef JucePlugin_VersionString
        { "version", JucePlugin_VersionString },
       #endif
        { "format", juce::String (juce::AudioProcessor::getWrapperTypeDescription (p->wrapperType)) },
        { "host", juce::PluginHostType().getHostDescription() },
        { "sample_rate", sr },
        { "block_size", p->getBlockSize() },
        { "latency_samples", p->getLatencySamples() },
        { "latency_ms", sr > 0 ? p->getLatencySamples() * 1000.0 / sr : 0.0 },
        { "channels", p->getTotalNumOutputChannels() },
        { "read_only", readOnly.load() },
        { "actions", names.isArray() ? names : juce::var (juce::Array<juce::var>()) } });
}

juce::var ClaudeBridge::listParams()
{
    juce::Array<juce::var> list;
    for (auto* base : host.processor->getParameters())
    {
        auto* p = dynamic_cast<juce::RangedAudioParameter*> (base);
        if (p == nullptr) continue;
        auto* o = new juce::DynamicObject();
        const auto& range = p->getNormalisableRange();
        o->setProperty ("id", p->getParameterID());
        o->setProperty ("name", p->getName (64));
        o->setProperty ("unit", p->getLabel());
        o->setProperty ("automatable", p->isAutomatable());
        if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (p))
        {
            juce::Array<juce::var> choices;
            for (auto& s : c->choices) choices.add (s);
            o->setProperty ("type", "choice");
            o->setProperty ("choices", choices);
            o->setProperty ("value", c->getIndex());
            o->setProperty ("default", (int) p->convertFrom0to1 (p->getDefaultValue()));
        }
        else if (auto* b = dynamic_cast<juce::AudioParameterBool*> (p))
        {
            o->setProperty ("type", "bool");
            o->setProperty ("value", b->get());
            o->setProperty ("default", p->getDefaultValue() > 0.5f);
        }
        else
        {
            o->setProperty ("type", dynamic_cast<juce::AudioParameterInt*> (p) != nullptr ? "int" : "float");
            o->setProperty ("min", range.start);
            o->setProperty ("max", range.end);
            if (range.interval > 0.0f) o->setProperty ("step", range.interval);
            o->setProperty ("value", p->convertFrom0to1 (p->getValue()));
            o->setProperty ("default", p->convertFrom0to1 (p->getDefaultValue()));
        }
        o->setProperty ("text", p->getCurrentValueAsText());
        list.add (juce::var (o));
    }
    return list;
}

juce::var ClaudeBridge::getParams (const juce::var& ids)
{
    auto* o = new juce::DynamicObject();
    for (auto* base : host.processor->getParameters())
        if (auto* p = dynamic_cast<juce::RangedAudioParameter*> (base))
        {
            const auto id = p->getParameterID();
            if (ids.isArray() && ! ids.getArray()->contains (id)) continue;
            o->setProperty (id, object ({ { "value", p->convertFrom0to1 (p->getValue()) },
                                          { "text", p->getCurrentValueAsText() } }));
        }
    return juce::var (o);
}

juce::var ClaudeBridge::setParams (const juce::var& values)
{
    auto* obj = values.getDynamicObject();
    if (obj == nullptr || obj->getProperties().isEmpty())
        return error ("values must be an object {parameter_id: value}");

    // validate everything first: a request is applied completely or not at all
    std::vector<std::pair<juce::RangedAudioParameter*, float>> changes;
    juce::StringArray problems;
    for (auto& prop : obj->getProperties())
    {
        const auto id = prop.name.toString();
        const auto& v = prop.value;
        juce::RangedAudioParameter* p = nullptr;
        for (auto* base : host.processor->getParameters())
            if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (base); r != nullptr && r->getParameterID() == id)
                p = r;
        if (p == nullptr) { problems.add ("unknown parameter '" + id + "'"); continue; }

        float norm = -1.0f;
        if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (p))
        {
            int index = -1;
            if (v.isString())
                for (int i = 0; i < c->choices.size(); ++i)
                    if (c->choices[i].equalsIgnoreCase (v.toString())) index = i;
            if (v.isInt() || v.isDouble() || v.isInt64()) index = (int) v;
            if (index < 0 || index >= c->choices.size())
                { problems.add (id + ": expected one of " + c->choices.joinIntoString (", ")); continue; }
            norm = p->convertTo0to1 ((float) index);
        }
        else if (dynamic_cast<juce::AudioParameterBool*> (p) != nullptr)
        {
            const auto s = v.toString().toLowerCase();
            if (v.isBool() || v.isInt() || v.isDouble()) norm = (bool) v ? 1.0f : 0.0f;
            else if (s == "on" || s == "true") norm = 1.0f;
            else if (s == "off" || s == "false") norm = 0.0f;
            else { problems.add (id + ": expected true/false"); continue; }
        }
        else
        {
            const auto& range = p->getNormalisableRange();
            if (v.isString())
                norm = p->getValueForText (v.toString());
            else if (v.isInt() || v.isDouble() || v.isInt64())
            {
                const auto x = (float) (double) v;
                if (! std::isfinite (x) || x < range.start || x > range.end)
                {
                    problems.add (id + ": " + juce::String (x) + " is outside " + juce::String (range.start)
                                  + " .. " + juce::String (range.end) + " " + p->getLabel());
                    continue;
                }
                norm = p->convertTo0to1 (x);
            }
            else { problems.add (id + ": expected a number"); continue; }
        }
        changes.emplace_back (p, juce::jlimit (0.0f, 1.0f, norm));
    }
    if (! problems.isEmpty())
        return error (problems.joinIntoString ("; "));

    juce::Array<juce::var> ids;
    for (auto& [p, norm] : changes)
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (norm);   // host sees it like a user edit: undo/automation stay coherent
        p->endChangeGesture();
        ids.add (p->getParameterID());
    }
    return getParams (ids);
}

juce::var ClaudeBridge::spectrum (const juce::var& params)
{
    if (host.tap == nullptr) return error ("this plugin has no analysis tap");
    const auto seconds = juce::jlimit (0.0, 30.0, params.hasProperty ("seconds") ? (double) params["seconds"] : 0.0);
    const auto octaveBands = params["resolution"].toString() == "octave";

    // is audio flowing? drain what is there, wait a little and look again
    std::vector<float> l ((size_t) fftSize), r ((size_t) fftSize);
    host.tap->readNew (l.data(), r.data(), fftSize);
    wait (150);
    const bool stale = host.tap->readNew (l.data(), r.data(), fftSize) == 0;

    const auto sr = host.tap->getSampleRate();
    juce::dsp::FFT fft (fftOrder);
    std::vector<float> window ((size_t) fftSize), mid ((size_t) fftSize * 2), side ((size_t) fftSize * 2);
    double windowPower = 0.0;
    for (int i = 0; i < fftSize; ++i)
    {
        window[(size_t) i] = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (float) fftSize);
        windowPower += window[(size_t) i] * window[(size_t) i];
    }
    std::vector<double> pMid ((size_t) fftSize / 2 + 1, 0.0), pSide ((size_t) fftSize / 2 + 1, 0.0);
    double sumL2 = 0.0, sumR2 = 0.0, sumLR = 0.0, peak = 0.0;
    int frames = 0;
    const auto hopMs = (int) (500.0 * fftSize / sr);   // 50 % overlap
    const auto start = juce::Time::getMillisecondCounter();
    do
    {
        host.tap->readLatest (l.data(), r.data(), fftSize);
        for (int i = 0; i < fftSize; ++i)
        {
            const double a = l[(size_t) i], b = r[(size_t) i];
            sumL2 += a * a; sumR2 += b * b; sumLR += a * b;
            peak = juce::jmax (peak, std::abs (a), std::abs (b));
            mid[(size_t) i] = 0.5f * (float) (a + b) * window[(size_t) i];
            side[(size_t) i] = 0.5f * (float) (a - b) * window[(size_t) i];
        }
        std::fill (mid.begin() + fftSize, mid.end(), 0.0f);
        std::fill (side.begin() + fftSize, side.end(), 0.0f);
        fft.performFrequencyOnlyForwardTransform (mid.data(), true);
        fft.performFrequencyOnlyForwardTransform (side.data(), true);
        for (size_t k = 0; k < pMid.size(); ++k)
        {
            pMid[k] += (double) mid[k] * mid[k];
            pSide[k] += (double) side[k] * side[k];
        }
        ++frames;
        if (seconds <= 0.0 || threadShouldExit()) break;
        wait (hopMs);
    } while (juce::Time::getMillisecondCounter() - start < (juce::uint32) (seconds * 1000.0));

    // band power = mean square of the signal in that band; reported in dB re a full-scale sine (AES17)
    const auto binHz = sr / fftSize;
    const auto norm = 2.0 / ((double) fftSize * windowPower * frames);
    juce::Array<juce::var> bands;
    const auto step = octaveBands ? 3 : 1;
    for (int k = octaveBands ? -15 : -17; k <= 13; k += step)
    {
        const auto centre = 1000.0 * std::pow (2.0, k / 3.0);
        const auto half = std::pow (2.0, step / 6.0);
        const auto lo = centre / half, hi = juce::jmin (centre * half, sr * 0.5);
        if (lo >= sr * 0.5) break;
        auto k0 = (size_t) std::ceil (lo / binHz), k1 = (size_t) std::floor (hi / binHz);
        if (k1 < k0) k0 = k1 = (size_t) std::round (centre / binHz);
        double m = 0.0, s = 0.0;
        for (auto b = k0; b <= k1 && b < pMid.size(); ++b) { m += pMid[b]; s += pSide[b]; }
        m *= norm; s *= norm;
        bands.add (object ({ { "hz", std::round (centre * 10.0) / 10.0 },
                             { "db", std::round (db (2.0 * (m + s)) * 10.0) / 10.0 },
                             { "mid_db", std::round (db (2.0 * m) * 10.0) / 10.0 },
                             { "side_db", std::round (db (2.0 * s) * 10.0) / 10.0 } }));
    }
    const auto n = (double) frames * fftSize;
    const auto rms = std::sqrt ((sumL2 + sumR2) / (2.0 * n));
    const auto corr = sumL2 > 0.0 && sumR2 > 0.0 ? sumLR / std::sqrt (sumL2 * sumR2) : 0.0;
    auto round1 = [] (double v) { return std::round (v * 10.0) / 10.0; };
    return object ({
        { "sample_rate", sr },
        { "window_seconds", fftSize / sr },
        { "frames_averaged", frames },
        { "stale", stale },
        { "unit", "dB re full-scale sine (AES17), mean power per band" },
        { "peak_dbfs", round1 (juce::Decibels::gainToDecibels (peak, -200.0)) },
        { "rms_dbfs", round1 (db (2.0 * rms * rms)) },
        { "crest_db", round1 (juce::Decibels::gainToDecibels (peak, -200.0) - juce::Decibels::gainToDecibels (rms, -200.0)) },
        { "correlation", std::round (corr * 1000.0) / 1000.0 },
        { "bands", bands } });
}
} // namespace xalza
