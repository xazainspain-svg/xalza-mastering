// End-to-end test of the Claude Link bridge: opt-in, loopback socket, token, parameters, meters,
// spectrum accuracy, read-only mode, state round trip and zero allocations on the audio thread.
// Usage: XazaBridgeTest            run the tests (HOME is redirected to a temp folder)
//        XazaBridgeTest --serve S  keep a test instance with a -6 dBFS 1 kHz tone alive for S seconds
#include <JuceHeader.h>
#include <atomic>
#include <cstdlib>
#include <new>
#include <thread>
#if JUCE_LINUX || JUCE_MAC
 #include <sys/stat.h>
#endif

// ---- allocation probe: counts heap allocations made by the audio thread ----------------------------
static std::atomic<bool> probeAudioThread { false };
static thread_local bool isAudioThread = false;
static std::atomic<int> audioAllocations { 0 };
void* operator new (std::size_t n)
{
    if (isAudioThread && probeAudioThread.load()) ++audioAllocations;
    if (auto* p = std::malloc (n ? n : 1)) return p;
    throw std::bad_alloc();
}
void operator delete (void* p) noexcept                 { std::free (p); }
void operator delete (void* p, std::size_t) noexcept    { std::free (p); }

using namespace xalza;

class TestPlugin : public PluginBase
{
public:
    TestPlugin() : PluginBase (layout(), false), gain (state.getRawParameterValue ("gain")) {}
    static juce::AudioProcessorValueTreeState::ParameterLayout layout()
    {
        juce::AudioProcessorValueTreeState::ParameterLayout l;
        l.add (floatParam ("gain", "Gain", -24.0f, 24.0f, 0.0f, "dB"));
        l.add (choiceParam ("mode", "Mode", { "Clean", "Warm", "Hot" }, 0));
        l.add (boolParam ("mono", "Mono", false));
        return l;
    }
    void prepareDsp (double, int, int) override {}
    void processDsp (juce::AudioBuffer<float>& b) override
    {
        b.applyGain (juce::Decibels::decibelsToGain (gain->load()));   // cached: no String on the audio thread
        reportGainReduction (-1.5f);
    }
    EditorSpec editorSpec() const override { return { "TEST", "", {} }; }
    juce::StringArray linkActions() const override { return { "ping" }; }
    juce::var runLinkAction (const juce::String&, const juce::var& args) override
    {
        auto* o = new juce::DynamicObject();
        o->setProperty ("pong", args["x"]);
        return juce::var (o);
    }
    std::atomic<float>* gain;
};

/** Feeds a sine (left = right) through the plugin in real time on its own thread. */
class AudioRunner : public juce::Thread
{
public:
    AudioRunner (TestPlugin& p, float amplitude, float hz, bool antiPhaseRight = false)
        : juce::Thread ("audio"), plugin (p), amp (amplitude), freq (hz), anti (antiPhaseRight) {}
    ~AudioRunner() override { stopThread (2000); }
    void run() override
    {
        isAudioThread = true;
        constexpr int block = 512;
        juce::AudioBuffer<float> buffer (2, block);
        juce::MidiBuffer midi;
        double phase = 0.0;
        const double inc = juce::MathConstants<double>::twoPi * freq / 48000.0;
        while (! threadShouldExit())
        {
            for (int i = 0; i < block; ++i, phase += inc)
            {
                const auto s = amp * (float) std::sin (phase);
                buffer.setSample (0, i, s);
                buffer.setSample (1, i, anti ? -s : s);
            }
            plugin.processBlock (buffer, midi);
            ++blocks;
            wait (10);   // ~ real time (512 / 48000 = 10.7 ms)
        }
    }
    std::atomic<int> blocks { 0 };

private:
    TestPlugin& plugin;
    float amp, freq;
    bool anti;
};

static int failures = 0;
static void check (bool ok, const juce::String& what)
{
    std::printf ("%s  %s\n", ok ? "PASS" : "FAIL", what.toRawUTF8());
    if (! ok) ++failures;
}

static bool waitFor (std::function<bool()> cond, int ms)
{
    for (int t = 0; t < ms; t += 50)
    {
        if (cond()) return true;
        juce::Thread::sleep (50);
    }
    return cond();
}

struct Client
{
    juce::StreamingSocket s;
    bool open (int port) { return s.connect ("127.0.0.1", port, 1000); }
    juce::String raw (const juce::String& line)
    {
        const auto out = (line + "\n").toStdString();
        s.write (out.data(), (int) out.size());
        std::string in;
        char c;
        while (s.waitUntilReady (true, 40000) == 1 && s.read (&c, 1, true) == 1 && c != '\n') in += c;
        return juce::String::fromUTF8 (in.data(), (int) in.size());
    }
    juce::var call (const juce::String& token, const juce::String& method, juce::var params = {})
    {
        auto* o = new juce::DynamicObject();
        o->setProperty ("token", token);
        o->setProperty ("id", 7);
        o->setProperty ("method", method);
        o->setProperty ("params", params);
        return juce::JSON::parse (raw (juce::JSON::toString (juce::var (o), true)));
    }
};

static juce::var obj (std::initializer_list<std::pair<const char*, juce::var>> props)
{
    auto* o = new juce::DynamicObject();
    for (auto& p : props) o->setProperty (p.first, p.second);
    return juce::var (o);
}

static juce::var bandAt (const juce::var& spectrum, double hz)
{
    for (auto& b : *spectrum["bands"].getArray())
        if (std::abs ((double) b["hz"] - hz) < hz * 0.05) return b;
    return {};
}

static void runTests (TestPlugin& plugin)
{
    const auto enabled = ClaudeBridge::baseDirectory().getChildFile ("enabled");
    ClaudeBridge::baseDirectory().deleteRecursively();

    plugin.setPlayConfigDetails (2, 2, 48000.0, 512);
    plugin.prepareToPlay (48000.0, 512);
    plugin.updateTrackProperties ({ juce::String ("Master Bus"), std::nullopt });

    juce::Thread::sleep (1300);
    auto instances = ClaudeBridge::baseDirectory().getChildFile ("instances");
    check (instances.findChildFiles (juce::File::findFiles, false, "*.json").isEmpty(), "off by default: no discovery file, no socket");

    enabled.create();
    juce::File disc;
    check (waitFor ([&]
    {
        auto f = instances.findChildFiles (juce::File::findFiles, false, "*.json");
        if (f.size() == 1) disc = f[0];
        return f.size() == 1;
    }, 2500), "opt-in file switches the link on");
    const auto d = juce::JSON::parse (disc);
    const auto port = (int) d["port"];
    const auto token = d["token"].toString();
    check (port > 0 && token.length() == 32, "discovery file has port and 128-bit token");
    check (waitFor ([&] { return juce::JSON::parse (disc)["track"].toString() == "Master Bus"; }, 2000), "discovery file carries the host track name");
   #if JUCE_LINUX || JUCE_MAC
    {
        struct stat st;
        stat (disc.getFullPathName().toRawUTF8(), &st);
        check ((st.st_mode & 0077) == 0, "discovery file is private to the user (0600)");
    }
   #endif
    {
        juce::StreamingSocket lan;
        const auto lanIp = juce::IPAddress::getLocalAddress().toString();
        check (lanIp == "127.0.0.1" || ! lan.connect (lanIp, port, 300), "not reachable from the network interface (loopback only)");
    }

    AudioRunner audio (plugin, 0.5f, 1000.0f);
    audio.startThread (juce::Thread::Priority::highest);
    juce::Thread::sleep (600);

    Client c;
    check (c.open (port), "client connects on 127.0.0.1");
    auto r = c.call ("0123456789abcdef0123456789abcdef", "info");
    check (r["error"].toString() == "unauthorised", "wrong token is refused");
    r = c.call (token, "info");
    check (r["result"]["plugin"].toString().isNotEmpty() && (double) r["result"]["sample_rate"] == 48000.0, "info");
    check (r["result"]["actions"][0].toString() == "ping", "info lists plugin actions");

    r = c.call (token, "list_params");
    check (r["result"].isArray() && r["result"].getArray()->size() == 4, "list_params returns every parameter (3 + host bypass)");
    check (r["result"][1]["choices"][2].toString() == "Hot", "choices are listed");

    probeAudioThread = true;   // from here on, the audio thread must not allocate
    r = c.call (token, "set_params", obj ({ { "values", obj ({ { "gain", -6.0 }, { "mode", "warm" }, { "mono", true } }) } }));
    check (std::abs ((double) r["result"]["gain"]["value"] + 6.0) < 0.01, "set float by value");
    check ((int) r["result"]["mode"]["value"] == 1, "set choice by name");
    check (plugin.state.getRawParameterValue ("mono")->load() > 0.5f, "set bool");

    r = c.call (token, "set_params", obj ({ { "values", obj ({ { "gain", 0.0 }, { "mode", "Lava" } }) } }));
    check (r["error"].toString().contains ("mode"), "invalid value is refused");
    check (std::abs (plugin.gain->load() + 6.0f) < 0.01f, "refused request changes nothing (atomic)");
    r = c.call (token, "set_params", obj ({ { "values", obj ({ { "gain", 99.0 } }) } }));
    check (r["error"].toString().contains ("outside"), "out-of-range value is refused, not clamped silently");

    c.call (token, "set_params", obj ({ { "values", obj ({ { "gain", 0.0 } }) } }));
    c.call (token, "reset_meters");
    juce::Thread::sleep (3500);
    r = c.call (token, "get_meters");
    const auto lufs = (double) r["result"]["lufs_short_term"];
    // BS.1770: a 0 dBFS 1 kHz sine in one channel reads -3.01 LUFS; -6.02 dB on two channels: -3.01 - 6.02 + 3.01
    check (std::abs (lufs + 6.02) < 0.2, "meters: short-term LUFS " + juce::String (lufs, 2) + " (expected -6.02)");
    const auto tp = (double) r["result"]["true_peak_max_dbtp"];
    check (std::abs (tp + 6.02) < 0.2, "meters: true peak " + juce::String (tp, 2) + " dBTP (expected -6.02)");
    check ((double) r["result"]["gain_reduction_max_db"] <= -1.4, "meters: gain reduction reported");

    r = c.call (token, "get_spectrum", obj ({ { "seconds", 1.0 } }));
    const auto& sp = r["result"];
    const auto b1k = bandAt (sp, 1000.0), b100 = bandAt (sp, 100.0);
    check (std::abs ((double) b1k["db"] + 6.02) < 0.15, "spectrum: 1 kHz band " + b1k["db"].toString() + " dB (expected -6.0)");
    check ((double) b100["db"] < -80.0, "spectrum: no leakage at 100 Hz (" + b100["db"].toString() + " dB)");
    check ((double) b1k["side_db"] < -100.0, "spectrum: mono signal has no side");
    check (std::abs ((double) sp["correlation"] - 1.0) < 0.001, "spectrum: correlation +1");
    check (std::abs ((double) sp["crest_db"] - 3.01) < 0.05, "spectrum: sine crest factor 3.01 dB");
    check ((int) sp["frames_averaged"] >= 4 && ! (bool) sp["stale"], "spectrum: averaged live audio");

    r = c.call (token, "action", obj ({ { "name", "ping" }, { "args", obj ({ { "x", 42 } }) } }));
    check ((int) r["result"]["pong"] == 42, "plugin action round trip");
    r = c.call (token, "action", obj ({ { "name", "rm -rf" } }));
    check (r["error"].toString().contains ("unknown action"), "unknown action refused");

    r = c.call (token, "get_state");
    const auto state = r["result"]["state"].toString();
    c.call (token, "set_params", obj ({ { "values", obj ({ { "gain", 12.0 } }) } }));
    r = c.call (token, "set_state", obj ({ { "state", state } }));
    check (waitFor ([&] { return std::abs (plugin.gain->load()) < 0.01f; }, 1000), "state round trip restores parameters");

    enabled.replaceWithText ("read-only");
    juce::Thread::sleep (1300);
    r = c.call (token, "set_params", obj ({ { "values", obj ({ { "gain", 3.0 } }) } }));
    check (r["error"].toString().contains ("read-only") && std::abs (plugin.gain->load()) < 0.01f, "read-only mode refuses writes");
    r = c.call (token, "get_meters");
    check (r["result"].isObject(), "read-only mode still reads");

    probeAudioThread = false;
    check (audio.blocks.load() > 300 && audioAllocations.load() == 0,
           "audio thread: " + juce::String (audio.blocks.load()) + " blocks, " + juce::String (audioAllocations.load()) + " allocations while Claude worked");

    // a browser (or anything that is not our protocol) is dropped
    {
        Client http;
        http.open (port);
        const auto reply = http.raw ("GET / HTTP/1.1\r\nHost: localhost\r\n\r");
        check (reply.isEmpty(), "non-protocol (HTTP) client is dropped");
    }

    enabled.deleteFile();
    check (waitFor ([&] { return ! disc.existsAsFile(); }, 2500), "removing the opt-in file closes the link");
    Client late;
    check (! late.open (port), "socket closed after switching off");
    audio.stopThread (2000);
}

int main (int argc, char** argv)
{
    const bool serve = argc > 2 && juce::String (argv[1]) == "--serve";
    juce::TemporaryFile home;
    if (! serve)
    {
        home.getFile().createDirectory();
        setenv ("HOME", home.getFile().getFullPathName().toRawUTF8(), 1);
    }
    juce::ScopedJuceInitialiser_GUI gui;
    auto plugin = std::make_unique<TestPlugin>();

    if (serve)
    {
        plugin->setPlayConfigDetails (2, 2, 48000.0, 512);
        plugin->prepareToPlay (48000.0, 512);
        plugin->updateTrackProperties ({ juce::String ("Test Bus"), std::nullopt });
        AudioRunner audio (*plugin, 0.5f, 1000.0f);
        audio.startThread();
        juce::Timer::callAfterDelay (juce::String (argv[2]).getIntValue() * 1000,
                                     [] { juce::MessageManager::getInstance()->stopDispatchLoop(); });
        juce::MessageManager::getInstance()->runDispatchLoop();
        audio.stopThread (2000);
        plugin.reset();
        return 0;
    }

    std::thread tests ([&]
    {
        runTests (*plugin);
        juce::MessageManager::callAsync ([] { juce::MessageManager::getInstance()->stopDispatchLoop(); });
    });
    juce::MessageManager::getInstance()->runDispatchLoop();
    tests.join();
    plugin.reset();
    home.getFile().deleteRecursively();
    std::printf ("\n%s (%d failures)\n", failures == 0 ? "ALL PASSED" : "FAILED", failures);
    return failures == 0 ? 0 : 1;
}
