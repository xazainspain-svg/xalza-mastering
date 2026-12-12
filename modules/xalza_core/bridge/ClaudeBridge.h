#pragma once

namespace xalza
{
/** XAZA Claude Link: lets the companion MCP server (tools/xaza-mcp) read and drive a plugin instance.

    Security / safety model
    - Off unless the user opts in: the file ~/.xaza/claude-link/enabled must exist (the MCP server's
      `--enable` creates it, `--disable` removes it). Checked once a second; switching it off closes
      the socket within a second. If the file contains "read-only", every write is refused.
    - Listens on 127.0.0.1 only, on an ephemeral port, one client at a time. Each request must carry a
      128-bit random token that is only written to a discovery file readable by the current user.
    - Real-time safe: the audio thread never sees this class. Meters are atomics, audio comes from a
      dedicated lock-free AudioTap that is only filled while the link is listening. Parameter, state
      and plugin-specific actions run on the message thread, never on the audio or socket thread.

    Wire format: one JSON object per line, {"token","id","method","params"} -> {"id","result"|"error"}. */
class ClaudeBridge : private juce::Thread
{
public:
    struct Host
    {
        juce::AudioProcessor* processor = nullptr;
        AudioTap* tap = nullptr;                                   // dedicated tap (not the UI ones)
        std::function<juce::var()> meters;                         // any thread, atomics only
        std::function<void()> resetMeters;                         // any thread, must be RT safe
        std::function<juce::StringArray()> actions;                // message thread: plugin-specific actions
        /** Message thread. Return a result object, or a var with an "error" property. */
        std::function<juce::var (const juce::String& action, const juce::var& args)> runAction;
    };

    explicit ClaudeBridge (Host);
    ~ClaudeBridge() override;

    /** Message thread (from AudioProcessor::updateTrackProperties). */
    void setTrackName (const juce::String& name);

    // exposed for tests ---------------------------------------------------------------------------
    static juce::File baseDirectory();                         // ~/.xaza/claude-link
    int getPort() const noexcept                               { return port.load(); }
    juce::String getToken() const                              { return token; }
    juce::File getDiscoveryFile() const                        { return discoveryFile; }
    /** Handles one request line (what the socket thread does), callable from any non-message thread. */
    juce::String handleLine (const juce::String& line);

private:
    void run() override;
    bool isEnabledByUser (bool& readOnly) const;
    void writeDiscovery();
    void startListening();
    void stopListening();
    void serve (juce::StreamingSocket&);
    juce::var dispatch (const juce::String& method, const juce::var& params, bool readOnly);
    /** Runs fn on the message thread and waits (timeout -> error). Never call from the message thread. */
    juce::var onMessageThread (std::function<juce::var()> fn, int timeoutMs = 2000);

    juce::var info();
    juce::var listParams();
    juce::var getParams (const juce::var& ids);
    juce::var setParams (const juce::var& values);
    juce::var spectrum (const juce::var& params);

    Host host;
    juce::String token, trackName;
    juce::File discoveryFile;
    std::unique_ptr<juce::StreamingSocket> listener;
    std::atomic<int> port { 0 };
    std::atomic<bool> discoveryDirty { true }, readOnly { false };
    std::shared_ptr<std::atomic<bool>> alive;
    juce::CriticalSection trackLock;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ClaudeBridge)
};
} // namespace xalza
