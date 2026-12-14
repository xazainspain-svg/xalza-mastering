#pragma once

namespace xalza
{
/** Meter values the host plugin exposes to the screen (read on the UI thread). */
struct MeterSnapshot
{
    float lufsM = -100, lufsS = -100, lufsI = -100, lra = 0;
    float truePeakDb = -100, truePeakMaxDb = -100;
    float gainReductionDb = 0;
    float ceilingDb = 0;
    bool hasGainReduction = false;
};

/** A draggable EQ node shown in the Equalizer mode. */
struct EqNode { float hz = 1000.0f, db = 0.0f; bool enabled = true; };

/** Where the screen gets its data. Taps may be null (e.g. a meter has no separate output).
    The eq* hooks are optional: plugins with an equaliser provide them for the interactive EQ mode. */
struct VisualSources
{
    AudioTap* input = nullptr;
    AudioTap* output = nullptr;
    std::function<MeterSnapshot()> meters;
    std::function<float (float hz)> eqResponseDb;
    std::function<std::vector<EqNode>()> eqNodes;
    std::function<void (int index, float hz, float db)> setEqNode;
    /** Plugin latency in samples: the Process view lines the input up with the output. */
    std::function<int()> latencySamples;
};

/** The 13 visual controls, 0..1. Stored in the plugin state, not automated by the host. */
struct VisualSettings
{
    float sensitivity = 0.5f, energy = 0.5f, complexity = 0.5f, speed = 0.4f, depth = 0.5f,
          fluidity = 0.5f, symmetry = 0.3f, rotation = 0.3f, persistence = 0.5f, density = 0.5f,
          deformation = 0.5f, intensity = 0.55f, contrast = 0.5f;
    bool autoMorph = false;

    static constexpr int numControls = 13;
    float& operator[] (int i) noexcept   { return (&sensitivity)[i]; }
    static const char* name (int i) noexcept;
    static const char* id (int i) noexcept;
};

/** XAZA VISUAL ENGINE: turns the real plugin signal into vector graphics on a simulated
    phosphor CRT. Artistic modes are procedural (geometry driven by the analysis); measurement
    modes are exact (XY, spectrum, scope, loudness...). Everything runs on the UI thread, frame by
    frame, synchronised to the display; nothing touches the audio thread. */
class VisualEngine : public juce::Component
{
public:
    enum Mode
    {
        // artistic (procedural)
        lissajous, psychedelicFlow, infiniteTunnel, fractalUniverse, wireframeWorld, sacredGeometry,
        toroidalField, particleSystem, liquidWave, cosmic, morphing, signature,
        // measurement (exact)
        equalizer, spectrum, oscilloscope, vectorscope, spectrogram, waveform, loudness, truePeak,
        gainReduction, correlation, inputOutput, spectrum3D, process,
        numModes
    };
    static constexpr int firstMeasurementMode = equalizer;
    static const char* modeName (int mode) noexcept;
    static bool isArtistic (int mode) noexcept { return mode < firstMeasurementMode; }

    VisualEngine();
    ~VisualEngine() override;

    void setSources (VisualSources s);
    void setMode (int m);
    int getMode() const noexcept { return mode; }

    VisualSettings settings;
    /** 0.25..1: upper bound for the internal render resolution. The engine lowers it on its own
        when frames take too long, and raises it again when there is headroom. */
    float qualityLimit = 1.0f;

    /** Stops rendering and switches the audio taps off. */
    void setActive (bool shouldBeActive);
    bool isActive() const noexcept { return active; }

    /** New random look (keeps the mode and sensitivity). */
    void randomize();

    /** Advance one frame (normally called from the display's vblank). Public for offline tests. */
    void tick (float dt);

    float getFps() const noexcept          { return fps; }
    float getRenderScale() const noexcept  { return renderScale; }
    const AudioFeatures& features() const noexcept { return analyzer.features(); }

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

    bool hasEqualizer() const noexcept { return (bool) sources.eqResponseDb; }

private:
    juce::Point<float> eqToScreen (float hz, float db) const noexcept;
    int draggingNode = -1;
    void drawEqualizer (float w);
    struct V3 { float x, y, z; };
    struct Projected { float x, y, depth; bool visible; };

    void ensureScreenSize();
    void drawMode (int m, float weight, float dt);
    Projected project (V3 p) const noexcept;
    void line3 (V3 a, V3 b, float intensity) noexcept;
    void point3 (V3 p, float intensity) noexcept;
    V3 rotate (V3 p) const noexcept;

    // artistic
    void drawLissajous (float w);
    void drawFlow (float w);
    void drawTunnel (float w);
    void drawFractal (float w);
    void drawWorld (float w);
    void drawSacred (float w);
    void drawTorus (float w);
    void drawParticles (float w, float dt);
    void drawLiquid (float w);
    void drawCosmic (float w);
    void drawMorph (float w);
    void drawSignature (float w, float dt);
    // measurement
    void drawSpectrum (float w);
    void drawScope (float w);
    void drawVectorscope (float w);
    void drawSpectrogram (float w);
    void drawWaveform (float w);
    void drawHistory (float w, const std::vector<float>& hist, float minV, float maxV, float refLine);
    void drawInOut (float w);
    void drawSpectrum3D (float w, float dt);
    void drawProcess (float w, float dt);
    /** 3D spectrum: world (x = log frequency, y = level, z = time) -> render pixels. */
    juce::Point<float> wfProject (float x, float y, float z) const noexcept;
    void wfStroke (juce::Point<float> a, juce::Point<float> b, float intensity) noexcept;
    void drawOverlay (juce::Graphics&, juce::Rectangle<float> area);

    VisualSources sources;
    SignalAnalyzer analyzer, outputAnalyzer;
    PhosphorScreen screen;
    juce::Image image;
    CrtLook look;
    std::unique_ptr<juce::VBlankAttachment> vblank;
    double lastTime = 0.0;

    int mode = psychedelicFlow, previousMode = -1;
    float modeFade = 1.0f, morphTimer = 0.0f;
    bool active = true;

    // camera / animation state
    float phase = 0.0f, spin = 0.0f, yaw = 0.0f, pitch = 0.3f, boost = 0.0f;
    float camYaw = 0.0f, camPitch = 0.3f;   // effective camera for the mode being drawn
    // auto quality
    float renderScale = 0.8f, frameCost = 0.0f, fps = 0.0f, lastPixelScale = 0.0f;
    // mode state
    std::vector<V3> particles, particleVel, morphA;
    std::vector<V3> tunnelRing, tunnelPrev;   // drawTunnel scratch (no allocation per frame)
    std::vector<float> history, history2, waveMin, waveMax, newL, newR;
    std::vector<std::array<float, 48>> terrain;
    int terrainHead = 0, historyHead = 0;
    float ripples[8] {};
    int rippleHead = 0;
    juce::Random rng { 2026 };
    MeterSnapshot meters;
    // 3D spectrum: ring of level rows (0..1), occlusion horizon per pixel column, orbit camera
    static constexpr int wfRows = 96, wfCols = 160;
    std::vector<float> waterfall, horizon;
    std::vector<juce::Point<float>> wfPts;
    int waterfallHead = 0;
    float waterfallClock = 0.0f, orbitYaw = -0.12f, orbitPitch = 0.5f, orbitYaw0 = 0.0f, orbitPitch0 = 0.0f;
    bool orbiting = false;
    // Process view: input (latency-aligned) vs output, per frequency column and broadband
    juce::dsp::FFT procFft { SignalAnalyzer::fftOrder };
    std::vector<float> procWin, procBufL, procBufR, procIn, procOut, procPin, procPout, procDelta, procHold, procBroad, procCut;
    std::vector<uint8_t> procActive;
    float procBbIn = 0.0f, procBbOut = 0.0f, procBroadNow = 0.0f, procCutNow = 0.0f, procCutHz = 0.0f;
    int procHead = 0, procLatency = 0;
    bool procHasTaps = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VisualEngine)
};
} // namespace xalza
