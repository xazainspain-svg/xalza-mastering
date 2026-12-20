namespace xalza
{
namespace
{
    constexpr float pi = juce::MathConstants<float>::pi;
    constexpr float twoPi = juce::MathConstants<float>::twoPi;
    float smooth (float x) noexcept { x = juce::jlimit (0.0f, 1.0f, x); return x * x * (3.0f - 2.0f * x); }
    // cheap smooth pseudo-noise from layered sines (deterministic, no tables)
    float wave3 (float x, float y, float t) noexcept
    {
        return std::sin (x * 1.7f + t) * std::cos (y * 1.3f - t * 0.7f)
             + 0.5f * std::sin ((x + y) * 2.9f + t * 1.3f) * std::cos ((x - y) * 2.1f - t);
    }
    constexpr int historySize = 600;
}

const char* VisualSettings::name (int i) noexcept
{
    static const char* names[] = { "Sensitivity", "Energy", "Complexity", "Speed", "Depth", "Fluidity",
                                   "Symmetry", "Rotation", "Persistence", "Density", "Deformation",
                                   "Intensity", "Contrast" };
    return names[juce::jlimit (0, numControls - 1, i)];
}

const char* VisualSettings::id (int i) noexcept
{
    static const char* ids[] = { "sensitivity", "energy", "complexity", "speed", "depth", "fluidity",
                                 "symmetry", "rotation", "persistence", "density", "deformation",
                                 "intensity", "contrast" };
    return ids[juce::jlimit (0, numControls - 1, i)];
}

const char* VisualEngine::modeName (int m) noexcept
{
    static const char* names[] = { "Lissajous", "Psychedelic Flow", "Infinite Tunnel", "Fractal Universe",
                                   "Wireframe World", "Sacred Geometry", "Toroidal Field", "Particle System",
                                   "Liquid Wave", "Cosmic", "Morphing", "XAZA Signature",
                                   "Equalizer", "Spectrum", "Oscilloscope", "Vectorscope", "Spectrogram", "Waveform",
                                   "Loudness", "True Peak", "Gain Reduction", "Correlation", "In / Out", "3D Spectrum", "Process" };
    return names[juce::jlimit (0, (int) numModes - 1, m)];
}

VisualEngine::VisualEngine()
{
    setOpaque (true);
    particles.resize (4000);
    particleVel.resize (4000, { 0, 0, 0 });
    morphA.resize (1600);
    for (auto& p : particles)
        p = { rng.nextFloat() * 2 - 1, rng.nextFloat() * 2 - 1, rng.nextFloat() * 2 - 1 };
    history.assign (historySize, -100.0f);
    history2.assign (historySize, -100.0f);
    waveMin.assign (2048, 0.0f);
    waveMax.assign (2048, 0.0f);
    newL.assign (AudioTap::capacity / 2, 0.0f);
    newR.assign (AudioTap::capacity / 2, 0.0f);
    terrain.assign (40, {});
    waterfall.assign ((size_t) (wfRows * wfCols), 0.0f);
    horizon.assign (1600, 0.0f);
    wfPts.resize ((size_t) wfCols);
    {
        constexpr auto n = SignalAnalyzer::fftSize;
        procWin.resize ((size_t) n);
        juce::dsp::WindowingFunction<float>::fillWindowingTables (procWin.data(), (size_t) n, juce::dsp::WindowingFunction<float>::hann, false);
        procBufL.assign ((size_t) n, 0.0f);
        procBufR.assign ((size_t) n, 0.0f);
        procIn.assign ((size_t) n * 2, 0.0f);
        procOut.assign ((size_t) n * 2, 0.0f);
        for (auto* v : { &procPin, &procPout, &procDelta, &procHold })
            v->assign ((size_t) wfCols, 0.0f);
        procActive.assign ((size_t) wfCols, 0);
        procBroad.assign (historySize, 0.0f);
        procCut.assign (historySize, 0.0f);
    }

    vblank = std::make_unique<juce::VBlankAttachment> (this, [this]
    {
        const auto now = juce::Time::getMillisecondCounterHiRes() * 0.001;
        const auto dt = lastTime > 0.0 ? (float) (now - lastTime) : 1.0f / 60.0f;
        lastTime = now;
        if (active && isShowing())
        {
            // the editor scales its children with a transform (window resize), which does not call
            // resized(): follow the real pixel size so the screen stays sharp at any window size
            const auto pixelScale = (float) juce::Component::getApproximateScaleFactorForComponent (this);
            if (std::abs (pixelScale - lastPixelScale) > 0.01f) { lastPixelScale = pixelScale; ensureScreenSize(); }
            tick (dt);
            repaint();
        }
    });
}

VisualEngine::~VisualEngine()
{
    vblank.reset();
    setActive (false);   // the editor is closing: the audio thread stops copying
}

void VisualEngine::setSources (VisualSources s)
{
    sources = std::move (s);
    setActive (active);
}

void VisualEngine::setActive (bool shouldBeActive)
{
    active = shouldBeActive;
    if (sources.input != nullptr)  sources.input->setEnabled (active);
    if (sources.output != nullptr) sources.output->setEnabled (active);
    repaint();
}

void VisualEngine::setMode (int m)
{
    m = juce::jlimit (0, (int) numModes - 1, m);
    if (m == mode) return;
    previousMode = mode;
    mode = m;
    modeFade = 0.0f;
    // measurement modes start on a clean tube
    if (! isArtistic (m) || ! isArtistic (previousMode))
    {
        screen.clear();
        previousMode = -1;
        modeFade = 1.0f;
    }
    historyHead = 0;
    std::fill (history.begin(), history.end(), -100.0f);
    std::fill (history2.begin(), history2.end(), -100.0f);
    if (m == spectrum3D)
        std::fill (waterfall.begin(), waterfall.end(), 0.0f);
    if (m == process)
    {
        for (auto* v : { &procPin, &procPout, &procDelta, &procHold, &procBroad, &procCut })
            std::fill (v->begin(), v->end(), 0.0f);
        procBbIn = procBbOut = 0.0f;
    }
}

void VisualEngine::randomize()
{
    for (int i = 1; i < VisualSettings::numControls; ++i)   // keep sensitivity
        settings[i] = 0.15f + 0.85f * rng.nextFloat();
    settings.persistence = 0.3f + 0.6f * rng.nextFloat();
    settings.intensity = 0.4f + 0.5f * rng.nextFloat();
}

void VisualEngine::resized()
{
    ensureScreenSize();
}

void VisualEngine::ensureScreenSize()
{
    const auto scale = (float) juce::Component::getApproximateScaleFactorForComponent (this);
    const auto w = juce::jmin (1600.0f, (float) getWidth() * scale * renderScale);
    const auto h = juce::jmin (1000.0f, (float) getHeight() * scale * renderScale);
    screen.setSize ((int) w, (int) h);
}

// ---- 3D helpers --------------------------------------------------------------------------------
VisualEngine::V3 VisualEngine::rotate (V3 p) const noexcept
{
    const auto cy = std::cos (camYaw), sy = std::sin (camYaw), cp = std::cos (camPitch), sp = std::sin (camPitch);
    const V3 a { p.x * cy + p.z * sy, p.y, -p.x * sy + p.z * cy };
    return { a.x, a.y * cp - a.z * sp, a.y * sp + a.z * cp };
}

VisualEngine::Projected VisualEngine::project (V3 p) const noexcept
{
    const auto r = rotate (p);
    const auto camDist = 3.4f - settings.depth * 1.6f;
    const auto z = r.z + camDist;
    if (z < 0.15f)
        return { 0, 0, 0, false };
    const auto W = (float) screen.getWidth(), H = (float) screen.getHeight();
    const auto f = juce::jmin (W, H) * 0.62f * camDist;
    return { W * 0.5f + r.x * f / z, H * 0.5f - r.y * f / z, juce::jlimit (0.15f, 1.6f, camDist / z), true };
}

void VisualEngine::line3 (V3 a, V3 b, float intensity) noexcept
{
    const auto pa = project (a), pb = project (b);
    if (! pa.visible || ! pb.visible) return;
    screen.line (pa.x, pa.y, pb.x, pb.y, intensity * 0.5f * (pa.depth + pb.depth));
}

void VisualEngine::point3 (V3 p, float intensity) noexcept
{
    const auto pp = project (p);
    if (pp.visible) screen.point (pp.x, pp.y, intensity * pp.depth * 2.5f);   // a dot needs more energy than a stroke
}

// ---- frame -------------------------------------------------------------------------------------
void VisualEngine::tick (float dt)
{
    const auto start = juce::Time::getMillisecondCounterHiRes();
    dt = juce::jlimit (1.0e-3f, 0.1f, dt);
    fps += (1.0f / dt - fps) * 0.05f;

    analyzer.sensitivity = juce::Decibels::decibelsToGain (-12.0f + settings.sensitivity * 36.0f);
    outputAnalyzer.sensitivity = analyzer.sensitivity;
    auto* primary = sources.output != nullptr ? sources.output : sources.input;
    if (primary != nullptr)
        analyzer.update (*primary, dt);
    if (sources.input != nullptr && sources.output != nullptr && mode == inputOutput)
        outputAnalyzer.update (*sources.input, dt);   // "outputAnalyzer" holds the input here
    if (sources.meters)
        meters = sources.meters();

    const auto& f = analyzer.features();
    ensureScreenSize();

    // camera: slow drift + rotation control; transients push it
    const auto speed = 0.15f + settings.speed * 1.6f;
    boost = juce::jmax (boost * std::exp (-dt / 0.25f), f.transient * settings.energy);
    phase += dt * speed * (0.6f + f.envelope + boost * 1.5f);
    yaw += dt * (settings.rotation - 0.15f) * 0.9f * (0.5f + f.bands[AudioFeatures::mid]);
    pitch = 0.25f + 0.35f * std::sin (phase * 0.11f) * settings.depth;

    // auto morph: change artistic mode every 16 beats (or 12 s without tempo)
    if (settings.autoMorph && isArtistic (mode))
    {
        morphTimer += dt;
        const auto period = f.bpm > 0.0f ? 16.0f * 60.0f / f.bpm : 12.0f;
        if (morphTimer > period)
        {
            morphTimer = 0.0f;
            auto next = (mode + 1 + rng.nextInt (firstMeasurementMode - 1)) % firstMeasurementMode;
            setMode (next);
        }
    }

    // persistence: artistic modes use the control; measurements stay exact (history plots are
    // redrawn every frame, spectrogram/waveform scroll their own pixels)
    const auto keep = mode == spectrogram || mode == waveform;
    const auto historyMode = mode == loudness || mode == truePeak || mode == gainReduction || mode == correlation
                           || mode == spectrum3D || mode == process;
    if (! keep)
        screen.decay (isArtistic (mode) ? settings.persistence : historyMode ? 0.0f : 0.15f, dt);

    modeFade = juce::jmin (1.0f, modeFade + dt / 2.0f);   // 2 s cross-fade between geometries
    if (previousMode >= 0 && modeFade < 1.0f)
        drawMode (previousMode, 1.0f - smooth (modeFade), dt);
    drawMode (mode, previousMode >= 0 ? smooth (modeFade) : 1.0f, dt);
    if (modeFade >= 1.0f) previousMode = -1;
    if (isArtistic (mode))
        screen.limitExposure (0.25f + 0.5f * settings.contrast);

    look.persistence = settings.persistence;
    look.contrast = settings.contrast;
    look.brightness = 0.35f + 0.5f * settings.intensity;
    look.glow = 0.15f + 0.3f * settings.intensity;
    if (colours::flatFinish)
    {
        look.curvature = 0.0f;
        look.scanlines = 0.0f;
    }
    look.grid = (! isArtistic (mode) && mode != spectrum3D && mode != process) || mode == lissajous;
    screen.resolve (image, look);

    // auto quality: keep the frame under ~10 ms
    const auto cost = (float) (juce::Time::getMillisecondCounterHiRes() - start);
    frameCost += (cost - frameCost) * 0.1f;
    if (frameCost > 10.0f && renderScale > 0.3f)       renderScale *= 0.92f;
    else if (frameCost < 5.0f && renderScale < qualityLimit) renderScale = juce::jmin (qualityLimit, renderScale * 1.02f);
}

void VisualEngine::drawMode (int m, float w, float dt)
{
    // planar figures only tilt gently so they are never seen edge-on; the galaxy is seen from above
    const auto planar = m == lissajous || m == sacredGeometry || m == psychedelicFlow || m == signature || m == fractalUniverse;
    camYaw = planar ? 0.35f * std::sin (yaw) : yaw;
    camPitch = planar ? 0.25f * pitch : m == cosmic ? 0.9f + 0.3f * pitch : m == liquidWave ? 0.55f + 0.3f * pitch : pitch;
    switch (m)
    {
        case lissajous:       drawLissajous (w); break;
        case psychedelicFlow: drawFlow (w); break;
        case infiniteTunnel:  drawTunnel (w); break;
        case fractalUniverse: drawFractal (w); break;
        case wireframeWorld:  drawWorld (w); break;
        case sacredGeometry:  drawSacred (w); break;
        case toroidalField:   drawTorus (w); break;
        case particleSystem:  drawParticles (w, dt); break;
        case liquidWave:      drawLiquid (w); break;
        case cosmic:          drawCosmic (w); break;
        case morphing:        drawMorph (w); break;
        case signature:       drawSignature (w, dt); break;
        case equalizer:       drawEqualizer (w); break;
        case spectrum:        drawSpectrum (w); break;
        case oscilloscope:    drawScope (w); break;
        case vectorscope:     drawVectorscope (w); break;
        case spectrogram:     drawSpectrogram (w); break;
        case waveform:        drawWaveform (w); break;
        case loudness:
            history[(size_t) historyHead] = meters.lufsM;
            history2[(size_t) historyHead] = meters.lufsS;
            historyHead = (historyHead + 1) % historySize;
            drawHistory (w, history, -48.0f, 0.0f, -14.0f);
            break;
        case truePeak:
            history[(size_t) historyHead] = meters.truePeakDb;
            history2[(size_t) historyHead] = -100.0f;
            historyHead = (historyHead + 1) % historySize;
            drawHistory (w, history, -24.0f, 3.0f, meters.ceilingDb);
            break;
        case gainReduction:
            history[(size_t) historyHead] = meters.gainReductionDb;
            history2[(size_t) historyHead] = -100.0f;
            historyHead = (historyHead + 1) % historySize;
            drawHistory (w, history, -12.0f, 0.5f, 0.0f);
            break;
        case correlation:
            history[(size_t) historyHead] = analyzer.features().correlationMeter;
            history2[(size_t) historyHead] = -100.0f;
            historyHead = (historyHead + 1) % historySize;
            drawHistory (w, history, -1.0f, 1.0f, 0.0f);
            break;
        case inputOutput:     drawInOut (w); break;
        case spectrum3D:      drawSpectrum3D (w, dt); break;
        case process:         drawProcess (w, dt); break;
        default: break;
    }
}

// ---- artistic modes -----------------------------------------------------------------------------
// Mapping (brief): sub -> expansion, bass -> structural deformation, low-mid -> density,
// mid -> organic motion, high-mid -> complexity, high -> particles/detail, transients -> impulses,
// stereo width -> spatial opening, RMS -> overall intensity, centroid -> evolution of the shapes.
#define XAZA_FEATURES                                                                       \
    const auto& f = analyzer.features();                                                     \
    const auto sub = f.bands[AudioFeatures::sub], bass = f.bands[AudioFeatures::bass];       \
    const auto lowMid = f.bands[AudioFeatures::lowMid], mid = f.bands[AudioFeatures::mid];   \
    const auto hiMid = f.bands[AudioFeatures::highMid], high = f.bands[AudioFeatures::high]; \
    const auto E = 0.3f + settings.energy * 1.4f;                                            \
    const auto I = (0.012f + 0.045f * settings.intensity) * (0.35f + f.envelope) * w;          \
    juce::ignoreUnused (sub, bass, lowMid, mid, hiMid, high, E, I);

void VisualEngine::drawLissajous (float w)
{
    XAZA_FEATURES
    const auto& L = analyzer.left();
    const auto& R = analyzer.right();
    const auto n = (int) L.size();
    const auto folds = 1 + (int) std::round (settings.symmetry * 5.0f);
    const auto expand = 0.9f + sub * 0.5f * E;
    for (int s = 0; s < folds; ++s)
    {
        const auto rot = twoPi * (float) s / (float) folds + yaw * 0.3f;
        const auto c = std::cos (rot), sn = std::sin (rot);
        V3 prev {};
        for (int i = 0; i < n; ++i)
        {
            // classic goniometer orientation (mono = vertical), plus a helical z from time
            const auto m = (L[(size_t) i] + R[(size_t) i]) * 0.707f, sd = (L[(size_t) i] - R[(size_t) i]) * 0.707f;
            const auto x = sd * expand, y = m * expand;
            const auto z = settings.depth * ((float) i / (float) n - 0.5f) * (0.5f + f.width);
            const V3 p { x * c - y * sn, x * sn + y * c, z };
            if (i > 0) line3 (prev, p, I * 1.6f);
            prev = p;
        }
    }
}

void VisualEngine::drawFlow (float w)
{
    XAZA_FEATURES
    const auto lines = 40 + (int) (settings.density * 160.0f * (0.6f + lowMid));
    const auto steps = 20 + (int) (settings.complexity * 50.0f * (0.6f + hiMid));
    const auto folds = 1 + (int) std::round (settings.symmetry * 5.0f);
    const auto stepLen = 0.025f * (0.5f + settings.fluidity) * (0.6f + mid * E);
    const auto warp = 1.0f + settings.deformation * 2.0f * (0.4f + bass * E);
    for (int k = 0; k < lines; ++k)
    {
        const auto a0 = twoPi * (float) k / (float) lines + phase * 0.05f;
        const auto r0 = 0.15f + 0.85f * std::fmod ((float) k * 0.618f, 1.0f) * (0.8f + sub * 0.4f);
        for (int s = 0; s < folds; ++s)
        {
            const auto rot = twoPi * (float) s / (float) folds;
            auto x = r0 * std::cos (a0 + rot), y = r0 * std::sin (a0 + rot);
            V3 prev { x, y, 0 };
            for (int i = 0; i < steps; ++i)
            {
                const auto ang = wave3 (x * warp, y * warp, phase * 0.5f + f.centroid * 2.0f) * pi
                               + std::atan2 (y, x) + pi * 0.5f * settings.fluidity;
                x += std::cos (ang) * stepLen;
                y += std::sin (ang) * stepLen;
                const V3 p { x, y, settings.depth * 0.6f * std::sin ((float) i * 0.15f + phase) * (0.3f + mid) };
                line3 (prev, p, I * (1.0f - (float) i / (float) steps) * 1.2f);
                prev = p;
                if (x * x + y * y > 2.5f) break;
            }
        }
    }
}

void VisualEngine::drawTunnel (float w)
{
    XAZA_FEATURES
    const auto rings = 14 + (int) (settings.density * 26.0f);
    const auto sides = settings.complexity < 0.15f ? 48 : 3 + (int) (settings.complexity * 9.0f + hiMid * 3.0f);
    const auto travel = std::fmod (phase * 1.2f, 1.0f);
    const auto spacing = 0.45f;
    auto& ring = tunnelRing;
    auto& prevRing = tunnelPrev;
    ring.resize ((size_t) sides + 1);       // capacity is kept: allocates only the first time
    prevRing.resize ((size_t) sides + 1);
    for (int r = rings - 1; r >= 0; --r)
    {
        const auto zi = ((float) r - travel) * spacing;
        const auto z = zi - 1.0f;
        const auto ox = std::sin (zi * 0.35f + phase * 0.7f) * 0.35f * (0.4f + mid) * settings.fluidity;
        const auto oy = std::cos (zi * 0.27f + phase * 0.5f) * 0.25f * (0.4f + mid) * settings.fluidity;
        const auto twist = zi * settings.rotation * 0.4f + phase * 0.2f;
        for (int s = 0; s <= sides; ++s)
        {
            const auto a = twoPi * (float) s / (float) sides + twist;
            const auto rad = (0.75f + sub * 0.35f * E) * (1.0f + settings.deformation * 0.35f * bass * E * std::sin (a * 3.0f + phase * 2.0f + zi));
            ring[(size_t) s] = { ox + rad * std::cos (a), oy + rad * std::sin (a), z };
        }
        const auto fade = I * 1.4f * (1.0f - (float) r / (float) rings) * (1.0f + boost * 2.0f);
        for (int s = 0; s < sides; ++s)
        {
            line3 (ring[(size_t) s], ring[(size_t) s + 1], fade);
            if (r < rings - 1 && (s % juce::jmax (1, sides / 12) == 0))
                line3 (ring[(size_t) s], prevRing[(size_t) s], fade * 0.6f);
        }
        std::swap (ring, prevRing);
    }
    juce::ignoreUnused (rings);
}

void VisualEngine::drawFractal (float w)
{
    XAZA_FEATURES
    const auto branches = 2 + (int) std::round (settings.complexity * 2.0f);
    const auto maxDepth = 4 + (int) std::round (settings.complexity * 2.0f + hiMid);
    const auto spread = 0.45f + 0.5f * settings.deformation * (0.5f + bass) + 0.2f * std::sin (phase * 0.3f + f.centroid * 3.0f);
    const auto lenScale = 0.62f + 0.08f * lowMid;
    const auto folds = 3 + (int) std::round (settings.symmetry * 5.0f);

    std::function<void (V3, V3, float, int)> grow = [&] (V3 p, V3 d, float len, int depth)
    {
        const V3 q { p.x + d.x * len, p.y + d.y * len, p.z + d.z * len };
        line3 (p, q, I * (1.3f - 0.12f * (float) depth));
        if (depth >= maxDepth) { if (high > 0.3f) point3 (q, I * 4.0f * high); return; }
        for (int b = 0; b < branches; ++b)
        {
            const auto a = spread * ((float) b - 0.5f * (float) (branches - 1)) + 0.15f * std::sin (phase + (float) depth);
            const auto tw = phase * 0.3f + (float) b * 2.1f;
            // rotate d around a perpendicular axis (cheap: mix with a twisted orthogonal vector)
            const V3 o { -d.y * std::cos (tw) + d.z * std::sin (tw), d.x * std::cos (tw), -d.x * std::sin (tw) };
            V3 nd { d.x * std::cos (a) + o.x * std::sin (a), d.y * std::cos (a) + o.y * std::sin (a), d.z * std::cos (a) + o.z * std::sin (a) };
            const auto nl = std::sqrt (nd.x * nd.x + nd.y * nd.y + nd.z * nd.z) + 1.0e-6f;
            nd = { nd.x / nl, nd.y / nl, nd.z / nl };
            grow (q, nd, len * lenScale, depth + 1);
        }
    };
    const auto base = 0.32f * (0.85f + sub * 0.4f * E);
    for (int s = 0; s < folds; ++s)
    {
        const auto a = twoPi * (float) s / (float) folds;
        grow ({ 0, 0, 0 }, { std::cos (a), std::sin (a), 0.0f }, base, 0);
    }
}

void VisualEngine::drawWorld (float w)
{
    XAZA_FEATURES
    // spectrum history scrolls toward the camera as a mountain range
    const auto& spec = analyzer.spectrumDb();
    auto& rowNow = terrain[(size_t) terrainHead];
    const auto bins = (int) spec.size();
    for (int c = 0; c < 48; ++c)
    {
        const auto fr = 30.0f * std::pow (600.0f, (float) c / 47.0f);
        const auto k = juce::jlimit (1, bins - 1, (int) (fr / ((float) analyzer.sampleRate() / (float) (2 * bins))));
        rowNow[(size_t) c] = juce::jlimit (0.0f, 1.0f, (spec[(size_t) k] + 80.0f) / 70.0f);
    }
    terrainHead = (terrainHead + 1) % (int) terrain.size();

    const auto rows = (int) terrain.size();
    const auto cols = 16 + (int) (settings.density * 32.0f);
    const auto amp = 0.25f + settings.deformation * 0.6f * E;
    auto height = [&] (int r, int c)
    {
        const auto& row = terrain[(size_t) ((terrainHead - 1 - r + rows * 2) % rows)];
        const auto col = std::abs ((float) c / (float) (cols - 1) * 2.0f - 1.0f);   // mirrored valley
        return row[(size_t) juce::jlimit (0, 47, (int) (col * 47.0f))] * amp * (0.3f + col);
    };
    auto pos = [&] (int r, int c) -> V3
    {
        return { ((float) c / (float) (cols - 1) * 2.0f - 1.0f) * 2.2f, -0.6f + height (r, c), 1.6f - (float) r * 0.12f };
    };
    for (int r = 0; r < rows - 1; ++r)
        for (int c = 0; c < cols - 1; ++c)
        {
            const auto fade = I * (1.0f - (float) r / (float) rows);
            line3 (pos (r, c), pos (r, c + 1), fade);
            line3 (pos (r, c), pos (r + 1, c), fade * 0.7f);
        }

    // floating wireframe sphere, breathing with the sub
    const auto R = 0.35f * (0.8f + sub * 0.5f * E);
    const V3 centre { 0.0f, 0.55f + 0.1f * std::sin (phase), -1.2f };
    const auto lat = 6 + (int) (settings.complexity * 8.0f), lon = 10 + (int) (settings.complexity * 12.0f);
    for (int i = 1; i < lat; ++i)
        for (int j = 0; j < lon; ++j)
        {
            const auto th = pi * (float) i / (float) lat, ph1 = twoPi * (float) j / (float) lon + phase * 0.3f,
                       ph2 = twoPi * (float) (j + 1) / (float) lon + phase * 0.3f;
            const auto d = 1.0f + settings.deformation * 0.25f * bass * std::sin (th * 5.0f + phase * 3.0f);
            line3 ({ centre.x + R * d * std::sin (th) * std::cos (ph1), centre.y + R * d * std::cos (th), centre.z + R * d * std::sin (th) * std::sin (ph1) },
                   { centre.x + R * d * std::sin (th) * std::cos (ph2), centre.y + R * d * std::cos (th), centre.z + R * d * std::sin (th) * std::sin (ph2) }, I * 1.2f);
        }
}

void VisualEngine::drawSacred (float w)
{
    XAZA_FEATURES
    const auto n = 3 + (int) std::round (settings.symmetry * 9.0f);   // 3..12-fold
    const auto layers = 2 + (int) std::round (settings.complexity * 4.0f);
    const auto segs = 96;
    const auto band = [&] (int i) { return f.bands[(size_t) juce::jlimit (0, 5, i)]; };
    for (int l = 0; l < layers; ++l)
    {
        const auto e = band (l);
        const auto k = (float) (2 + (l * 2 + (int) (f.centroid * 4.0f)) % 7);          // rose petals
        const auto R = (0.35f + 0.22f * (float) l) * (0.85f + sub * 0.3f * E) * (1.0f + 0.25f * e * E);
        const auto rot = phase * 0.15f * (l % 2 == 0 ? 1.0f : -1.0f) * (0.5f + settings.rotation);
        V3 prev {};
        for (int i = 0; i <= segs * 2; ++i)
        {
            const auto t = twoPi * (float) i / (float) (segs * 2);
            const auto r = R * (0.6f + 0.4f * std::cos (k * t * (float) n / 4.0f + rot * 2.0f) * (0.5f + settings.deformation));
            const V3 p { r * std::cos (t + rot), r * std::sin (t + rot), settings.depth * 0.3f * std::sin (k * t + phase) * e };
            if (i > 0) line3 (prev, p, I * (0.7f + e));
            prev = p;
        }
        // flower of life: ring of n circles on this layer
        if (l < 3)
        {
            const auto cr = R * 0.5f;
            for (int c = 0; c < n; ++c)
            {
                const auto ca = twoPi * (float) c / (float) n + rot;
                const V3 cc { R * 0.5f * std::cos (ca), R * 0.5f * std::sin (ca), 0 };
                V3 pv {};
                for (int i = 0; i <= 48; ++i)
                {
                    const auto t = twoPi * (float) i / 48.0f;
                    const V3 p { cc.x + cr * std::cos (t), cc.y + cr * std::sin (t), 0 };
                    if (i > 0) line3 (pv, p, I * 0.5f * (0.5f + band (l + 2)));
                    pv = p;
                }
            }
        }
    }
}

void VisualEngine::drawTorus (float w)
{
    XAZA_FEATURES
    const auto U = 16 + (int) (settings.density * 32.0f), V = 10 + (int) (settings.complexity * 16.0f);
    const auto Rm = 0.75f * (0.85f + sub * 0.35f * E);
    const auto rm = 0.28f * (1.0f + 0.4f * f.envelope);
    auto pt = [&] (int i, int j) -> V3
    {
        const auto u = twoPi * (float) i / (float) U, v = twoPi * (float) j / (float) V;
        const auto d = 1.0f + settings.deformation * (0.5f * bass * E * std::sin (3.0f * u + phase * 2.0f)
                                                       + 0.3f * mid * std::sin (5.0f * v - phase * 3.0f));
        const auto r = rm * d;
        return { (Rm + r * std::cos (v)) * std::cos (u), r * std::sin (v) * (1.0f + f.width), (Rm + r * std::cos (v)) * std::sin (u) };
    };
    for (int i = 0; i < U; ++i)
        for (int j = 0; j < V; ++j)
        {
            line3 (pt (i, j), pt (i + 1, j), I);
            line3 (pt (i, j), pt (i, j + 1), I * 0.8f);
        }
}

void VisualEngine::drawParticles (float w, float dt)
{
    XAZA_FEATURES
    const auto count = 500 + (int) (settings.density * 3500.0f);
    const auto shape = (int) (phase * 0.05f) % 3;   // sphere / ring / X, changes slowly
    if (f.onset)
        for (int i = 0; i < count; ++i)   // transient: radial explosion
        {
            auto& p = particles[(size_t) i];
            const auto l = std::sqrt (p.x * p.x + p.y * p.y + p.z * p.z) + 0.05f;
            const auto k = settings.energy * 2.5f * (0.5f + f.transient) / l;
            particleVel[(size_t) i] = { particleVel[(size_t) i].x + p.x * k, particleVel[(size_t) i].y + p.y * k, particleVel[(size_t) i].z + p.z * k };
        }
    const auto pull = 2.0f + settings.fluidity * 4.0f;
    for (int i = 0; i < count; ++i)
    {
        auto& p = particles[(size_t) i];
        auto& v = particleVel[(size_t) i];
        const auto t = (float) i / (float) count;
        V3 target {};
        const auto rr = 0.8f * (0.8f + sub * 0.4f * E);
        if (shape == 0)
        {
            const auto th = std::acos (1.0f - 2.0f * t), ph = (float) i * 2.39996f;
            target = { rr * std::sin (th) * std::cos (ph), rr * std::cos (th), rr * std::sin (th) * std::sin (ph) };
        }
        else if (shape == 1)
        {
            const auto a = twoPi * t * 3.0f;
            target = { rr * std::cos (a), 0.15f * std::sin (a * 7.0f + phase), rr * std::sin (a) };
        }
        else
        {
            const auto arm = i % 2 == 0 ? 1.0f : -1.0f, s = t * 2.0f - 1.0f;
            target = { s * rr, s * rr * arm, 0.1f * std::sin (t * 40.0f + phase) };
        }
        const auto swirl = wave3 (p.x * 2.0f, p.y * 2.0f, phase) * mid * settings.deformation;
        v.x += ((target.x - p.x) * pull - p.z * swirl) * dt;
        v.y += (target.y - p.y) * pull * dt;
        v.z += ((target.z - p.z) * pull + p.x * swirl) * dt;
        const auto damp = std::exp (-dt * (2.0f + 3.0f * (1.0f - settings.fluidity)));
        v = { v.x * damp, v.y * damp, v.z * damp };
        const V3 old = p;
        p = { p.x + v.x * dt, p.y + v.y * dt, p.z + v.z * dt };
        const auto spd = std::abs (v.x) + std::abs (v.y) + std::abs (v.z);
        if (spd > 0.4f) line3 (old, p, I * 0.8f);
        point3 (p, I * (2.0f + 4.0f * high));
    }
}

void VisualEngine::drawLiquid (float w)
{
    XAZA_FEATURES
    if (f.onset) { ripples[rippleHead] = f.time; rippleHead = (rippleHead + 1) % 8; }
    const auto N = 18 + (int) (settings.density * 30.0f);
    auto h = [&] (float x, float z)
    {
        auto y = 0.10f * bass * E * std::sin (x * 2.0f + phase * 1.5f)
               + 0.06f * mid * std::sin (z * 3.5f - phase * 2.0f + x)
               + 0.03f * hiMid * std::sin ((x + z) * 7.0f + phase * 3.0f) * settings.complexity * 2.0f;
        const auto d = std::sqrt (x * x + z * z);
        for (auto rt : ripples)
        {
            const auto age = f.time - rt;
            if (age > 0.0f && age < 3.0f)
                y += 0.18f * settings.deformation * std::exp (-age * 1.5f) * std::sin ((d - age * 1.2f * (0.5f + settings.fluidity)) * 12.0f)
                     * std::exp (-std::abs (d - age * 1.2f * (0.5f + settings.fluidity)) * 3.0f);
        }
        return y * (1.0f + sub);
    };
    auto pos = [&] (int i, int j) -> V3
    {
        const auto x = ((float) i / (float) (N - 1) * 2.0f - 1.0f) * 1.4f, z = ((float) j / (float) (N - 1) * 2.0f - 1.0f) * 1.4f;
        return { x, -0.2f + h (x, z), z };
    };
    for (int i = 0; i < N; ++i)
        for (int j = 0; j < N; ++j)
        {
            if (i < N - 1) line3 (pos (i, j), pos (i + 1, j), I);
            if (j < N - 1) line3 (pos (i, j), pos (i, j + 1), I * 0.6f);
        }
}

void VisualEngine::drawCosmic (float w)
{
    XAZA_FEATURES
    const auto stars = 600 + (int) (settings.density * 2400.0f);
    const auto arms = 2 + (int) std::round (settings.complexity * 4.0f);
    juce::Random r (7);   // fixed galaxy, animated by orbit
    for (int i = 0; i < stars; ++i)
    {
        const auto rad = std::pow (r.nextFloat(), 0.7f) * (0.95f + sub * 0.25f * E);
        const auto arm = (float) (i % arms) / (float) arms * twoPi;
        const auto spread = (r.nextFloat() - 0.5f) * 0.6f * (1.0f - rad * 0.5f) * (0.5f + settings.deformation);
        const auto orbit = phase * 0.4f / (0.25f + std::sqrt (rad));            // Keplerian-ish
        const auto a = arm + rad * 4.0f * (0.5f + settings.fluidity) + spread + orbit;
        const V3 p { rad * std::cos (a), (r.nextFloat() - 0.5f) * 0.08f * (1.0f + bass), rad * std::sin (a) };
        const auto twinkle = 1.0f + high * 3.0f * (r.nextFloat() > 0.9f ? 1.0f : 0.0f);
        point3 (p, I * 2.5f * twinkle * (1.2f - rad * 0.6f));
    }
    // core and orbits
    for (int k = 0; k < 3; ++k)
    {
        const auto R = 0.35f + 0.3f * (float) k, e = 0.35f + 0.1f * (float) k;
        V3 prev {};
        for (int i = 0; i <= 96; ++i)
        {
            const auto t = twoPi * (float) i / 96.0f;
            const V3 p { R * std::cos (t), R * e * std::sin (t) * std::sin ((float) k), R * std::sin (t) * 0.4f };
            if (i > 0) line3 (prev, p, I * 0.35f);
            prev = p;
        }
        const auto t = phase * (1.0f + (float) k * 0.5f);
        point3 ({ R * std::cos (t), R * e * std::sin (t) * std::sin ((float) k), R * std::sin (t) * 0.4f }, I * 12.0f * (0.5f + lowMid));
    }
    for (int i = 0; i < 40; ++i)
        point3 ({ (r.nextFloat() - 0.5f) * 0.1f, (r.nextFloat() - 0.5f) * 0.1f, (r.nextFloat() - 0.5f) * 0.1f }, I * 6.0f * (0.5f + bass * E));
}

void VisualEngine::drawMorph (float w)
{
    XAZA_FEATURES
    const auto n = 400 + (int) (settings.density * 1200.0f);
    const auto cycle = phase * 0.12f * (0.5f + settings.fluidity);
    const auto a = (int) cycle % 6, b = (a + 1) % 6;
    const auto blend = smooth ((std::fmod (cycle, 1.0f) - 0.3f) / 0.4f);
    const auto rr = 0.75f * (0.85f + sub * 0.35f * E);
    auto shape = [&] (int s, float t, int i) -> V3
    {
        switch (s)
        {
            case 0: { const auto th = std::acos (1.0f - 2.0f * t), ph = (float) i * 2.39996f;
                      return { rr * std::sin (th) * std::cos (ph), rr * std::cos (th), rr * std::sin (th) * std::sin (ph) }; }
            case 1: { const auto u = t * twoPi * 12.0f, v = t * twoPi;
                      return { (rr + 0.25f * std::cos (u)) * std::cos (v), 0.25f * std::sin (u), (rr + 0.25f * std::cos (u)) * std::sin (v) }; }
            case 2: { const auto e = (int) (t * 12.0f) % 12; const auto s2 = std::fmod (t * 12.0f, 1.0f) * 2.0f - 1.0f;   // cube edges
                      const float c[12][3] = { {0,1,1},{0,-1,1},{0,1,-1},{0,-1,-1},{1,0,1},{-1,0,1},{1,0,-1},{-1,0,-1},{1,1,0},{-1,1,0},{1,-1,0},{-1,-1,0} };
                      return { (c[e][0] == 0 ? s2 : c[e][0]) * rr * 0.6f, (c[e][1] == 0 ? s2 : c[e][1]) * rr * 0.6f, (c[e][2] == 0 ? s2 : c[e][2]) * rr * 0.6f }; }
            case 3: { const auto h = t * 2.0f - 1.0f, an = t * twoPi * 6.0f;                                              // double helix
                      const auto side = i % 2 == 0 ? 0.0f : pi;
                      return { 0.45f * rr * std::cos (an + side), h * rr * 1.2f, 0.45f * rr * std::sin (an + side) }; }
            case 4: { const auto an = t * twoPi, k = 2.0f + std::round (f.centroid * 4.0f);                              // 3D rose
                      const auto r2 = rr * std::cos (k * an);
                      return { r2 * std::cos (an), r2 * std::sin (an), 0.3f * rr * std::sin (an * 3.0f) }; }
            default: { const auto s2 = t * 2.0f - 1.0f; const auto arm = i % 2 == 0 ? 1.0f : -1.0f;                        // X
                       return { s2 * rr, s2 * rr * arm, 0.08f * std::sin (t * 60.0f) }; }
        }
    };
    V3 prev {};
    for (int i = 0; i < n; ++i)
    {
        const auto t = (float) i / (float) n;
        const auto pa = shape (a, t, i), pb = shape (b, t, i);
        auto p = V3 { pa.x + (pb.x - pa.x) * blend, pa.y + (pb.y - pa.y) * blend, pa.z + (pb.z - pa.z) * blend };
        const auto nz = 1.0f + settings.deformation * 0.25f * bass * E * wave3 (p.x * 3.0f, p.y * 3.0f, phase);
        p = { p.x * nz, p.y * nz, p.z * nz };
        point3 (p, I * (2.0f + 3.0f * high));
        if (i > 0 && settings.complexity > 0.6f && i % 2 == 0) line3 (prev, p, I * 0.3f * (settings.complexity - 0.5f));
        prev = p;
    }
}

void VisualEngine::drawSignature (float w, float dt)
{
    XAZA_FEATURES
    juce::ignoreUnused (dt);
    // a 3D X built from two square beams; the arms split apart on transients
    const auto split = 0.15f * boost * settings.deformation * 2.0f;
    const auto len = 0.95f * (0.85f + sub * 0.35f * E);
    const auto thick = 0.07f + 0.05f * bass;
    const auto edges = 4 + (int) (settings.complexity * 4.0f);
    for (int arm = 0; arm < 2; ++arm)
    {
        const auto ang = (arm == 0 ? 1.0f : -1.0f) * pi * 0.25f;
        const V3 dir { std::sin (ang), std::cos (ang), 0 };
        const V3 nrm { std::cos (ang), -std::sin (ang), 0 };
        const auto off = (arm == 0 ? 1.0f : -1.0f) * split;
        for (int e = 0; e < edges; ++e)
        {
            const auto t = twoPi * (float) e / (float) edges + phase * 0.5f;
            const V3 o { nrm.x * std::cos (t) * thick, nrm.y * std::cos (t) * thick, std::sin (t) * thick + off };
            line3 ({ -dir.x * len + o.x, -dir.y * len + o.y, o.z }, { dir.x * len + o.x, dir.y * len + o.y, o.z }, I * 1.3f);
        }
        // particles streaming outwards along the arm, density = highs
        const auto count = 60 + (int) (settings.density * 300.0f * (0.4f + high));
        for (int i = 0; i < count; ++i)
        {
            const auto s = std::fmod ((float) i * 0.618f + phase * 0.25f * (1.0f + f.envelope), 1.0f) * 2.0f - 1.0f;
            const auto j = (float) ((i * 7919) % 100) / 100.0f - 0.5f;
            point3 ({ dir.x * s * len + nrm.x * j * thick * 3.0f, dir.y * s * len + nrm.y * j * thick * 3.0f, off + j * thick * 2.0f }, I * 3.0f);
        }
    }
    // centre pulse ring
    V3 prev {};
    const auto R = 0.15f + 0.25f * f.transient * settings.energy;
    for (int i = 0; i <= 64; ++i)
    {
        const auto t = twoPi * (float) i / 64.0f;
        const V3 p { R * std::cos (t), R * std::sin (t), 0 };
        if (i > 0) line3 (prev, p, I * (0.5f + f.transient * 2.0f));
        prev = p;
    }
}
#undef XAZA_FEATURES

// ---- measurement modes (exact, no artistic mapping) ---------------------------------------------
void VisualEngine::drawSpectrum (float w)
{
    const auto& spec = analyzer.spectrumDb();
    const auto W = (float) screen.getWidth(), H = (float) screen.getHeight();
    const auto binHz = (float) analyzer.sampleRate() / (float) SignalAnalyzer::fftSize;
    float px = -1, py = 0;
    for (int x = 0; x < (int) W; x += 2)
    {
        const auto hz = 20.0f * std::pow (1000.0f, (float) x / W);
        const auto k = hz / binHz;
        const auto k0 = juce::jlimit (1, (int) spec.size() - 2, (int) k);
        const auto db = spec[(size_t) k0] + (spec[(size_t) k0 + 1] - spec[(size_t) k0]) * (k - (float) k0);
        const auto y = H * (1.0f - juce::jlimit (0.0f, 1.0f, (db + 96.0f) / 96.0f));
        if (px >= 0) screen.line (px, py, (float) x, y, 0.35f * w);
        px = (float) x; py = y;
    }
}

void VisualEngine::drawScope (float w)
{
    const auto& L = analyzer.left();
    const auto& R = analyzer.right();
    const auto n = (int) L.size();
    const auto W = (float) screen.getWidth(), H = (float) screen.getHeight();
    const auto span = juce::jmin (n / 2, (int) (analyzer.sampleRate() * 0.02));   // 20 ms window
    int trig = n - span - 1;
    for (int i = n - span - 1; i > n / 4; --i)                                   // rising zero crossing
        if (L[(size_t) i - 1] < 0.0f && L[(size_t) i] >= 0.0f) { trig = i; break; }
    trig = juce::jmin (trig, n - span - 1);
    for (int ch = 0; ch < 2; ++ch)
    {
        const auto& d = ch == 0 ? L : R;
        const auto cy = H * (ch == 0 ? 0.3f : 0.7f);
        for (int i = 1; i < span; ++i)
            screen.line (W * (float) (i - 1) / (float) span, cy - d[(size_t) (trig + i - 1)] * H * 0.2f,
                         W * (float) i / (float) span, cy - d[(size_t) (trig + i)] * H * 0.2f, 0.5f * w);
    }
}

void VisualEngine::drawVectorscope (float w)
{
    const auto& L = analyzer.left();
    const auto& R = analyzer.right();
    const auto W = (float) screen.getWidth(), H = (float) screen.getHeight();
    const auto s = juce::jmin (W, H) * 0.45f;
    for (size_t i = 0; i < L.size(); ++i)
    {
        const auto m = (L[i] + R[i]) * 0.707f, sd = (R[i] - L[i]) * 0.707f;   // mono = vertical, L left
        screen.point (W * 0.5f + sd * s, H * 0.5f - m * s, 0.25f * w);
    }
    // correlation bar along the bottom
    const auto c = analyzer.features().correlationMeter;
    screen.line (W * 0.5f, H * 0.95f, W * 0.5f + c * W * 0.4f, H * 0.95f, 1.5f * w);
}

void VisualEngine::drawSpectrogram (float w)
{
    juce::ignoreUnused (w);
    const auto& spec = analyzer.spectrumDb();
    const auto W = screen.getWidth(), H = screen.getHeight();
    const auto binHz = (float) analyzer.sampleRate() / (float) SignalAnalyzer::fftSize;
    screen.scrollLeft (2);
    for (int y = 0; y < H; ++y)
    {
        const auto hz = 20.0f * std::pow (1000.0f, 1.0f - (float) y / (float) H);
        const auto k = juce::jlimit (1, (int) spec.size() - 1, (int) (hz / binHz));
        const auto v = juce::jlimit (0.0f, 1.0f, (spec[(size_t) k] + 90.0f) / 80.0f);
        auto* row = screen.row (y);
        row[W - 1] = row[W - 2] = v * v * 1.5f;
    }
}

void VisualEngine::drawWaveform (float w)
{
    juce::ignoreUnused (w);
    auto* tap = sources.output != nullptr ? sources.output : sources.input;
    const auto W = (float) screen.getWidth(), H = (float) screen.getHeight();
    float mn = 0, mx = 0;
    if (tap != nullptr)
    {
        // use the analyzer's latest block (the tap's new-frame cursor belongs to the analyzer)
        const auto& L = analyzer.left();
        const auto& R = analyzer.right();
        const auto recent = juce::jmin ((int) L.size(), (int) (analyzer.sampleRate() / 60.0));
        for (int i = (int) L.size() - recent; i < (int) L.size(); ++i)
        {
            const auto v = 0.5f * (L[(size_t) i] + R[(size_t) i]);
            mn = juce::jmin (mn, v); mx = juce::jmax (mx, v);
        }
    }
    screen.scrollLeft (2);
    screen.line (W - 2.0f, H * 0.5f - mx * H * 0.45f, W - 2.0f, H * 0.5f - mn * H * 0.45f, 1.2f);
    screen.line (W - 1.0f, H * 0.5f - mx * H * 0.45f, W - 1.0f, H * 0.5f - mn * H * 0.45f, 1.2f);
}

void VisualEngine::drawHistory (float w, const std::vector<float>& hist, float minV, float maxV, float refLine)
{
    const auto W = (float) screen.getWidth(), H = (float) screen.getHeight();
    auto toY = [&] (float v) { return H * (1.0f - juce::jlimit (0.0f, 1.0f, (v - minV) / (maxV - minV))); };
    for (int pass = 0; pass < 2; ++pass)
    {
        const auto& h = pass == 0 ? hist : history2;
        float px = -1, py = 0;
        for (int i = 0; i < historySize; ++i)
        {
            const auto v = h[(size_t) ((historyHead + i) % historySize)];
            if (v <= -99.0f) { px = -1; continue; }
            const auto x = W * (float) i / (float) (historySize - 1), y = toY (v);
            if (px >= 0) screen.line (px, py, x, y, (pass == 0 ? 0.6f : 0.3f) * w);
            px = x; py = y;
        }
    }
    for (float x = 0; x < W; x += 6.0f)   // dashed reference (target / ceiling / 0)
        screen.line (x, toY (refLine), x + 3.0f, toY (refLine), 0.25f * w);
}

void VisualEngine::drawInOut (float w)
{
    // output spectrum bright, input dim: shows exactly what the processing changes
    const auto W = (float) screen.getWidth(), H = (float) screen.getHeight();
    const auto binHz = (float) analyzer.sampleRate() / (float) SignalAnalyzer::fftSize;
    for (int pass = 0; pass < 2; ++pass)
    {
        const auto& spec = pass == 0 ? outputAnalyzer.spectrumDb() : analyzer.spectrumDb();
        float px = -1, py = 0;
        for (int x = 0; x < (int) W; x += 2)
        {
            const auto hz = 20.0f * std::pow (1000.0f, (float) x / W);
            const auto k = juce::jlimit (1, (int) spec.size() - 1, (int) (hz / binHz));
            const auto y = H * (1.0f - juce::jlimit (0.0f, 1.0f, (spec[(size_t) k] + 96.0f) / 96.0f));
            if (px >= 0) screen.line (px, py, (float) x, y, (pass == 0 ? 0.12f : 0.4f) * w);
            px = (float) x; py = y;
        }
    }
}

// ---- interactive equaliser -----------------------------------------------------------------------
juce::Point<float> VisualEngine::eqToScreen (float hz, float db) const noexcept
{
    const auto area = getLocalBounds().toFloat().reduced (0.0f, 24.0f);
    const auto x = area.getX() + area.getWidth() * std::log10 (juce::jlimit (20.0f, 20000.0f, hz) / 20.0f) / 3.0f;
    const auto y = area.getCentreY() - area.getHeight() * 0.5f * juce::jlimit (-1.0f, 1.0f, db / 18.0f);
    return { x, y };
}

// ---- 3D spectrum ----------------------------------------------------------------------------------
// A waterfall of the real spectrum: frequency runs left to right (log 20 Hz..20 kHz), level rises
// (-90..0 dB, same sine calibration as the Spectrum mode) and time recedes from the front (newest)
// to the back (~4 s). Rows are drawn front to back with a floating-horizon test, so ridges hide what
// is behind them like a solid surface. No allocation: every buffer is sized in the constructor.
namespace
{
    constexpr float wfX = 1.3f, wfY = 0.9f, wfFront = 0.9f, wfBack = -1.25f, wfRate = 24.0f, wfFloorDb = -90.0f;
    float wfColToHz (float c) noexcept { return 20.0f * std::pow (1000.0f, c / (float) (160 - 1)); }
    float wfHzToX (float hz) noexcept  { return (std::log10 (hz / 20.0f) / 3.0f * 2.0f - 1.0f) * wfX; }
}

juce::Point<float> VisualEngine::wfProject (float x, float y, float z) const noexcept
{
    const auto cy = std::cos (orbitYaw), sy = std::sin (orbitYaw), cp = std::cos (orbitPitch), sp = std::sin (orbitPitch);
    const auto x1 = x * cy + z * sy, z1 = -x * sy + z * cy;
    const auto y2 = y * cp - z1 * sp, z2 = y * sp + z1 * cp;
    constexpr float camDist = 3.6f;
    const auto W = (float) screen.getWidth(), H = (float) screen.getHeight();
    const auto f = juce::jmin (W * 1.0f, H * 1.4f);
    const auto depth = juce::jmax (0.5f, camDist - z2);
    return { W * 0.5f + x1 * f / depth, H * 0.5f - (y2 - 0.25f) * f / depth };
}

void VisualEngine::wfStroke (juce::Point<float> a, juce::Point<float> b, float intensity) noexcept
{
    // draw only the parts above the horizon, then raise the horizon (hidden-line removal)
    if (b.x < a.x) std::swap (a, b);
    const auto W = juce::jmin (screen.getWidth(), (int) horizon.size());
    const auto x0 = juce::jmax (0, (int) std::ceil (a.x)), x1 = juce::jmin (W - 1, (int) std::floor (b.x));
    if (x1 < x0) return;
    const auto slope = b.x - a.x > 1.0e-4f ? (b.y - a.y) / (b.x - a.x) : 0.0f;
    int runStart = -1;
    float runY = 0.0f, lastY = 0.0f;
    for (int px = x0; px <= x1; ++px)
    {
        const auto y = a.y + slope * ((float) px - a.x);
        auto& hz = horizon[(size_t) px];
        const auto visible = y < hz - 0.5f;
        if (visible)
        {
            if (runStart < 0) { runStart = px; runY = y; }
            lastY = y;
            hz = y;
        }
        if ((! visible || px == x1) && runStart >= 0)
        {
            const auto end = visible ? px : px - 1;
            screen.line ((float) runStart, runY, (float) end, lastY, intensity);
            if (end == runStart) screen.point ((float) runStart, runY, intensity);
            runStart = -1;
        }
    }
}

void VisualEngine::drawSpectrum3D (float w, float dt)
{
    // new rows at a fixed rate, whatever the frame rate
    waterfallClock += dt;
    const auto& spec = analyzer.spectrumDb();
    const auto bins = (int) spec.size();
    const auto binHz = (float) analyzer.sampleRate() / (float) SignalAnalyzer::fftSize;
    for (int pushed = 0; waterfallClock >= 1.0f / wfRate && pushed < 3; ++pushed)
    {
        waterfallClock -= 1.0f / wfRate;
        waterfallHead = (waterfallHead + 1) % wfRows;
        auto* row = waterfall.data() + (size_t) waterfallHead * (size_t) wfCols;
        for (int c = 0; c < wfCols; ++c)
        {
            // peak of the bins this column covers (interpolated where a column is narrower than a bin)
            const auto lo = wfColToHz ((float) c - 0.5f) / binHz, hi = wfColToHz ((float) c + 0.5f) / binHz;
            float db;
            if (hi - lo < 1.0f)
            {
                const auto k = wfColToHz ((float) c) / binHz;
                const auto k0 = juce::jlimit (1, bins - 2, (int) k);
                db = spec[(size_t) k0] + (spec[(size_t) k0 + 1] - spec[(size_t) k0]) * juce::jlimit (0.0f, 1.0f, k - (float) k0);
            }
            else
            {
                db = -200.0f;
                for (int k = juce::jlimit (1, bins - 1, (int) lo); k <= juce::jlimit (1, bins - 1, (int) hi); ++k)
                    db = juce::jmax (db, spec[(size_t) k]);
            }
            row[c] = juce::jlimit (0.0f, 1.0f, (db - wfFloorDb) / -wfFloorDb);
        }
    }
    if (waterfallClock > 1.0f) waterfallClock = 0.0f;

    const auto W = screen.getWidth();
    const auto H = (float) screen.getHeight();
    std::fill (horizon.begin(), horizon.begin() + juce::jmin (W, (int) horizon.size()), H + 1.0f);

    auto colX = [] (int c) { return ((float) c / (float) (wfCols - 1) * 2.0f - 1.0f) * wfX; };
    auto rowZ = [] (int r) { return wfFront + (wfBack - wfFront) * (float) r / (float) (wfRows - 1); };

    // front edge of the floor (always in front of the surface)
    screen.line (wfProject (-wfX, 0.0f, wfFront).x, wfProject (-wfX, 0.0f, wfFront).y,
                 wfProject (wfX, 0.0f, wfFront).x, wfProject (wfX, 0.0f, wfFront).y, 0.25f * w);

    // rows, newest (front) to oldest (back)
    for (int r = 0; r < wfRows; ++r)
    {
        const auto* row = waterfall.data() + (size_t) (((waterfallHead - r) % wfRows + wfRows) % wfRows) * (size_t) wfCols;
        const auto z = rowZ (r);
        const auto age = 1.0f - 0.7f * (float) r / (float) (wfRows - 1);
        for (int c = 0; c < wfCols; ++c)
            wfPts[(size_t) c] = wfProject (colX (c), row[c] * wfY, z);
        const auto base = (r == 0 ? 0.6f : 0.3f) * age * w;
        for (int c = 0; c < wfCols - 1; ++c)
            wfStroke (wfPts[(size_t) c], wfPts[(size_t) c + 1], base * (0.35f + 0.65f * juce::jmax (row[c], row[c + 1])));
    }

    // back wall graticule (visible only above the surface): frequency lines and -30/-60 dB lines
    const auto grid = 0.12f * w;
    for (auto hz : { 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f })
        wfStroke (wfProject (wfHzToX (hz), 0.0f, wfBack), wfProject (wfHzToX (hz), wfY, wfBack), grid);
    for (auto db : { 0.0f, -30.0f, -60.0f })
    {
        const auto y = (db - wfFloorDb) / -wfFloorDb * wfY;
        wfStroke (wfProject (-wfX, y, wfBack), wfProject (wfX, y, wfBack), grid);
    }
    // side edges of the floor
    for (auto x : { -wfX, wfX })
        wfStroke (wfProject (x, 0.0f, wfFront), wfProject (x, 0.0f, wfBack), grid);
}

// ---- Process view ---------------------------------------------------------------------------------
// What the plugin really does to the audio: the output spectrum divided by the input spectrum,
// both read from the plugin's own taps at the same position, the input delayed by the plugin
// latency so the two windows hold the same music. Top: gain change per frequency (live curve and a
// 1.2 s hold). Bottom: broadband change and the deepest cut over the last ~10 s. A de-esser shows its
// dip only in the sibilance band and only while an "s" is sung; a compressor shows a broadband drop.
namespace
{
    constexpr float procTop = 0.10f, procMid = 0.58f, procHistTop = 0.68f, procHistBot = 0.93f, procRange = 18.0f,
                    procHistMax = 6.0f, procHistMin = -24.0f, procGate = 1.0e-9f;   // -90 dB per column
}

void VisualEngine::drawProcess (float w, float dt)
{
    constexpr auto n = SignalAnalyzer::fftSize;
    procHasTaps = sources.input != nullptr && sources.output != nullptr;
    if (! procHasTaps) return;

    procLatency = juce::jlimit (0, AudioTap::capacity / 2 - n, sources.latencySamples ? sources.latencySamples() : 0);
    const auto end = sources.output->position();
    const auto smoothA = 1.0f - std::exp (-dt / 0.05f);
    const auto binHz = (float) analyzer.sampleRate() / (float) n;

    for (int pass = 0; pass < 2; ++pass)
    {
        auto& data = pass == 0 ? procIn : procOut;
        auto* tap = pass == 0 ? sources.input : sources.output;
        tap->readEndingAt (procBufL.data(), procBufR.data(), n, end - (uint64_t) (pass == 0 ? procLatency : 0));
        double energy = 0.0;
        for (int i = 0; i < n; ++i)
        {
            const auto l = procBufL[(size_t) i], r = procBufR[(size_t) i];
            energy += (double) (l * l + r * r);
            data[(size_t) i] = 0.5f * (l + r) * procWin[(size_t) i];
        }
        std::fill (data.begin() + n, data.end(), 0.0f);
        procFft.performFrequencyOnlyForwardTransform (data.data(), true);
        auto& bb = pass == 0 ? procBbIn : procBbOut;
        bb += ((float) (energy / (double) n) - bb) * smoothA;

        // power per display column (log 20 Hz..20 kHz), sine at 0 dBFS -> 1.0 in its column
        auto& pw = pass == 0 ? procPin : procPout;
        const auto norm = 4.0f / (float) n;
        for (int c = 0; c < wfCols; ++c)
        {
            const auto lo = wfColToHz ((float) c - 0.5f) / binHz, hi = wfColToHz ((float) c + 0.5f) / binHz;
            float p = 0.0f;
            const auto k0 = juce::jlimit (1, n / 2 - 1, (int) std::floor (lo)), k1 = juce::jlimit (k0, n / 2 - 1, (int) std::floor (hi));
            for (int k = k0; k <= k1; ++k)
            {
                const auto m = data[(size_t) k] * norm;
                p += m * m;
            }
            pw[(size_t) c] += (p - pw[(size_t) c]) * smoothA;
        }
    }

    // gain change per column
    const auto holdK = std::exp (-dt / 1.2f);
    procCutNow = 0.0f;
    procCutHz = 0.0f;
    for (int c = 0; c < wfCols; ++c)
    {
        const auto pin = procPin[(size_t) c], pout = procPout[(size_t) c];
        const auto active = pin > procGate || pout > procGate;
        procActive[(size_t) c] = active ? 1 : 0;
        const auto d = active ? juce::jlimit (-60.0f, 60.0f, 10.0f * std::log10 ((pout + procGate * 0.01f) / (pin + procGate * 0.01f))) : 0.0f;
        procDelta[(size_t) c] = d;
        auto& h = procHold[(size_t) c];
        h *= holdK;
        if (std::abs (d) > std::abs (h)) h = d;
        if (d < procCutNow) { procCutNow = d; procCutHz = wfColToHz ((float) c); }
    }
    procBroadNow = (procBbIn > 1.0e-10f || procBbOut > 1.0e-10f)
                     ? juce::jlimit (-60.0f, 60.0f, 10.0f * std::log10 ((procBbOut + 1.0e-12f) / (procBbIn + 1.0e-12f))) : 0.0f;
    procBroad[(size_t) procHead] = procBroadNow;
    procCut[(size_t) procHead] = procCutNow;
    procHead = (procHead + 1) % historySize;

    // ---- draw
    const auto W = (float) screen.getWidth(), H = (float) screen.getHeight();
    const auto top = H * procTop, bot = H * procMid, zero = 0.5f * (top + bot), half = 0.5f * (bot - top);
    auto yOf = [&] (float db) { return zero - juce::jlimit (-procRange, procRange, db) / procRange * half; };
    auto xOf = [&] (int c) { return W * (float) c / (float) (wfCols - 1); };
    screen.line (0.0f, zero, W, zero, 0.2f * w);
    for (int c = 0; c < wfCols; ++c)
        if (procActive[(size_t) c] && std::abs (procDelta[(size_t) c]) > 0.1f)
            screen.line (xOf (c), zero, xOf (c), yOf (procDelta[(size_t) c]), 0.06f * w);   // filled area
    for (int c = 0; c < wfCols - 1; ++c)
    {
        screen.line (xOf (c), yOf (procHold[(size_t) c]), xOf (c + 1), yOf (procHold[(size_t) c + 1]), 0.15f * w);
        screen.line (xOf (c), yOf (procDelta[(size_t) c]), xOf (c + 1), yOf (procDelta[(size_t) c + 1]), 0.55f * w);
    }

    const auto hTop = H * procHistTop, hBot = H * procHistBot;
    auto yHist = [&] (float db) { return hTop + (procHistMax - juce::jlimit (procHistMin, procHistMax, db)) / (procHistMax - procHistMin) * (hBot - hTop); };
    screen.line (0.0f, yHist (0.0f), W, yHist (0.0f), 0.2f * w);
    for (int i = 1; i < historySize; ++i)
    {
        const auto a = (size_t) ((procHead + i - 1) % historySize), b = (size_t) ((procHead + i) % historySize);
        const auto x0 = W * (float) (i - 1) / (float) (historySize - 1), x1 = W * (float) i / (float) (historySize - 1);
        screen.line (x0, yHist (procCut[a]), x1, yHist (procCut[b]), 0.18f * w);
        screen.line (x0, yHist (procBroad[a]), x1, yHist (procBroad[b]), 0.5f * w);
    }
}

void VisualEngine::drawEqualizer (float w)
{
    // spectrum behind (dim), exact response curve in front (bright)
    drawSpectrum (w * 0.35f);
    if (! sources.eqResponseDb) return;
    const auto W = (float) screen.getWidth(), H = (float) screen.getHeight();
    const auto sx = W / juce::jmax (1.0f, (float) getWidth()), sy = H / juce::jmax (1.0f, (float) getHeight());
    float px = -1, py = 0;
    for (int x = 0; x < (int) W; x += 2)
    {
        const auto hz = 20.0f * std::pow (1000.0f, (float) x / W);
        const auto p = eqToScreen (hz, sources.eqResponseDb (hz));
        const auto y = p.y * sy;
        if (px >= 0) screen.line (px, py, (float) x, y, 0.9f * w);
        px = (float) x; py = y;
    }
    juce::ignoreUnused (sx);
}

void VisualEngine::mouseDown (const juce::MouseEvent& e)
{
    draggingNode = -1;
    orbiting = mode == spectrum3D;
    orbitYaw0 = orbitYaw;
    orbitPitch0 = orbitPitch;
    if (mode != equalizer || ! sources.eqNodes) return;
    const auto nodes = sources.eqNodes();
    float best = 14.0f;
    for (int i = 0; i < (int) nodes.size(); ++i)
    {
        const auto d = eqToScreen (nodes[(size_t) i].hz, nodes[(size_t) i].db).getDistanceFrom (e.position);
        if (d < best) { best = d; draggingNode = i; }
    }
}

void VisualEngine::mouseDrag (const juce::MouseEvent& e)
{
    if (orbiting)
    {
        const auto d = e.getOffsetFromDragStart().toFloat();
        orbitYaw = juce::jlimit (-0.6f, 0.6f, orbitYaw0 + d.x * 0.006f);
        orbitPitch = juce::jlimit (0.12f, 0.95f, orbitPitch0 + d.y * 0.005f);
        return;
    }
    if (draggingNode < 0 || ! sources.setEqNode) return;
    const auto area = getLocalBounds().toFloat().reduced (0.0f, 24.0f);
    const auto hz = 20.0f * std::pow (1000.0f, juce::jlimit (0.0f, 1.0f, (e.position.x - area.getX()) / area.getWidth()));
    const auto db = juce::jlimit (-18.0f, 18.0f, (area.getCentreY() - e.position.y) / (area.getHeight() * 0.5f) * 18.0f);
    sources.setEqNode (draggingNode, hz, db);
}

void VisualEngine::mouseUp (const juce::MouseEvent&) { draggingNode = -1; orbiting = false; }

void VisualEngine::mouseDoubleClick (const juce::MouseEvent&)
{
    if (mode == spectrum3D) { orbitYaw = -0.12f; orbitPitch = 0.5f; }   // default view
}

// ---- paint -------------------------------------------------------------------------------------
void VisualEngine::paint (juce::Graphics& g)
{
    const auto area = getLocalBounds().toFloat();
    g.fillAll (colours::crtBlack);
    if (! active)
    {
        g.setColour (colours::crtGrid);
        g.setFont (fonts::mono (14.0f));
        g.drawText ("VISUAL ENGINE OFF", area, juce::Justification::centred);
        return;
    }
    if (image.isValid())
    {
        g.setImageResamplingQuality (juce::Graphics::mediumResamplingQuality);
        g.drawImage (image, area, juce::RectanglePlacement::stretchToFit);
    }
    drawOverlay (g, area);
}

void VisualEngine::drawOverlay (juce::Graphics& g, juce::Rectangle<float> area)
{
    const auto text = colours::phosphor.withAlpha (0.75f), dim = colours::green.withAlpha (0.45f);
    g.setFont (fonts::mono (12.0f));
    auto r = area.reduced (14.0f, 10.0f);
    auto top = r.removeFromTop (16.0f);
    g.setColour (text);
    g.drawText (juce::String (modeName (mode)).toUpperCase() + (isArtistic (mode) ? "   [ART]" : "   [MEASURE]"),
                top, juce::Justification::centredLeft);
    const auto& f = analyzer.features();
    g.setColour (dim);
    g.drawText (juce::String ((int) std::round (fps)) + " FPS  " + (f.bpm > 0 ? juce::String (f.bpm, 1) + " BPM" : juce::String ("--- BPM")),
                top, juce::Justification::centredRight);

    // scale labels for the measurement modes
    g.setFont (fonts::mono (10.0f));
    g.setColour (dim);
    if (mode == equalizer)
    {
        if (sources.eqNodes)
        {
            const auto nodes = sources.eqNodes();
            for (int i = 0; i < (int) nodes.size(); ++i)
            {
                if (! nodes[(size_t) i].enabled) continue;
                const auto p = eqToScreen (nodes[(size_t) i].hz, nodes[(size_t) i].db);
                const auto box = juce::Rectangle<float> (12.0f, 12.0f).withCentre (p);
                g.setColour (colours::crtBlack);
                g.fillRect (box);
                g.setColour (i == draggingNode ? colours::phosphor : colours::green);
                g.drawRect (box, 1.5f);
                g.drawText (juce::String (i + 1), box.translated (0, -14), juce::Justification::centred);
            }
        }
        else
        {
            g.drawText ("NO EQUALISER IN THIS PLUGIN", area, juce::Justification::centred);
        }
        for (auto db : { -12.0f, -6.0f, 0.0f, 6.0f, 12.0f })
            g.drawText ((db > 0 ? "+" : "") + juce::String ((int) db), juce::Rectangle<float> (area.getX() + 6.0f, eqToScreen (20.0f, db).y - 6.0f, 30.0f, 12.0f),
                        juce::Justification::centredLeft);
    }
    if (mode == spectrum || mode == inputOutput || mode == spectrogram || mode == equalizer)
    {
        const float freqs[] = { 50, 100, 200, 500, 1000, 2000, 5000, 10000 };
        for (auto fr : freqs)
        {
            const auto t = std::log10 (fr / 20.0f) / 3.0f;
            const auto label = fr >= 1000 ? juce::String ((int) fr / 1000) + "k" : juce::String ((int) fr);
            if (mode == spectrogram)
                g.drawText (label, juce::Rectangle<float> (area.getX() + 4.0f, area.getY() + area.getHeight() * (1.0f - t) - 6.0f, 40.0f, 12.0f), juce::Justification::centredLeft);
            else
                g.drawText (label, juce::Rectangle<float> (area.getX() + area.getWidth() * t - 20.0f, area.getBottom() - 18.0f, 40.0f, 12.0f), juce::Justification::centred);
        }
        if (mode == inputOutput)
            g.drawText ("DIM = INPUT   BRIGHT = OUTPUT", r.removeFromBottom (30.0f).removeFromTop (14.0f), juce::Justification::centredRight);
    }
    if (mode == spectrum3D && screen.getWidth() > 0)
    {
        const auto sx = area.getWidth() / (float) screen.getWidth(), sy = area.getHeight() / (float) screen.getHeight();
        auto toArea = [&] (juce::Point<float> p) { return juce::Point<float> (area.getX() + p.x * sx, area.getY() + p.y * sy); };
        for (auto fr : { 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f })
        {
            const auto p = toArea (wfProject (wfHzToX (fr), 0.0f, wfFront));
            const auto label = fr >= 1000 ? juce::String ((int) fr / 1000) + "k" : juce::String ((int) fr);
            g.drawText (label, juce::Rectangle<float> (40.0f, 12.0f).withCentre (p.translated (0.0f, 10.0f)), juce::Justification::centred);
        }
        for (auto db : { 0.0f, -30.0f, -60.0f })
        {
            const auto p = toArea (wfProject (-wfX, (db - wfFloorDb) / -wfFloorDb * wfY, wfBack));
            g.drawText (juce::String ((int) db) + " dB", juce::Rectangle<float> (p.x - 50.0f, p.y - 6.0f, 46.0f, 12.0f), juce::Justification::centredRight);
        }
    }
    if (mode == process)
    {
        auto yA = [&] (float frac) { return area.getY() + area.getHeight() * frac; };
        if (! procHasTaps)
            g.drawText ("THIS PLUGIN HAS NO SEPARATE INPUT / OUTPUT", area, juce::Justification::centred);
        const auto zero = 0.5f * (procTop + procMid), half = 0.5f * (procMid - procTop);
        for (auto db : { 12.0f, 6.0f, 0.0f, -6.0f, -12.0f })
            g.drawText ((db > 0 ? "+" : "") + juce::String ((int) db), juce::Rectangle<float> (area.getX() + 6.0f, yA (zero - db / procRange * half) - 6.0f, 30.0f, 12.0f),
                        juce::Justification::centredLeft);
        for (auto db : { 0.0f, -12.0f, -24.0f })
            g.drawText (juce::String ((int) db), juce::Rectangle<float> (area.getX() + 6.0f,
                        yA (procHistTop + (procHistMax - db) / (procHistMax - procHistMin) * (procHistBot - procHistTop)) - 6.0f, 30.0f, 12.0f),
                        juce::Justification::centredLeft);
        for (auto fr : { 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f })
        {
            const auto t = std::log10 (fr / 20.0f) / 3.0f;
            const auto label = fr >= 1000 ? juce::String ((int) fr / 1000) + "k" : juce::String ((int) fr);
            g.drawText (label, juce::Rectangle<float> (area.getX() + area.getWidth() * t - 20.0f, yA (procMid) + 2.0f, 40.0f, 12.0f), juce::Justification::centred);
        }
        g.drawText ("GAIN CHANGE BY FREQUENCY  (OUTPUT / INPUT)", juce::Rectangle<float> (r.getX(), yA (procTop) - 2.0f, r.getWidth(), 12.0f), juce::Justification::centredRight);
        g.drawText ("LAST 10 s:  BRIGHT = BROADBAND   DIM = DEEPEST CUT", juce::Rectangle<float> (r.getX(), yA (procHistTop) - 14.0f, r.getWidth(), 12.0f), juce::Justification::centredRight);
    }
    auto bottom = r.removeFromBottom (14.0f);
    g.setColour (text);
    switch (mode)
    {
        case vectorscope: case correlation:
            g.drawText ("CORRELATION " + juce::String (f.correlationMeter, 2) + "   WIDTH " + juce::String ((int) (f.width * 100)) + "%",
                        bottom, juce::Justification::centredLeft); break;
        case loudness:
            g.drawText ("M " + juce::String (meters.lufsM, 1) + "  S " + juce::String (meters.lufsS, 1) + "  I "
                        + juce::String (meters.lufsI, 1) + " LUFS   LRA " + juce::String (meters.lra, 1) + " LU   (- - - -14 LUFS)",
                        bottom, juce::Justification::centredLeft); break;
        case truePeak:
            g.drawText ("TRUE PEAK " + juce::String (meters.truePeakDb, 1) + " dBTP   MAX " + juce::String (meters.truePeakMaxDb, 1),
                        bottom, juce::Justification::centredLeft); break;
        case gainReduction:
            g.drawText (meters.hasGainReduction ? "GAIN REDUCTION " + juce::String (meters.gainReductionDb, 1) + " dB"
                                                : juce::String ("NO GAIN REDUCTION IN THIS PLUGIN"),
                        bottom, juce::Justification::centredLeft); break;
        case process:
            g.drawText ("DEEPEST CUT " + juce::String (procCutNow, 1) + " dB"
                        + (procCutNow < -0.05f ? " @ " + (procCutHz >= 1000.0f ? juce::String (procCutHz / 1000.0f, 1) + " kHz" : juce::String ((int) procCutHz) + " Hz") : juce::String())
                        + "   BROADBAND " + juce::String (procBroadNow, 1) + " dB   ALIGNED " + juce::String (procLatency) + " SMP",
                        bottom, juce::Justification::centredLeft); break;
        case spectrum3D:
            g.drawText ("3D SPECTRUM   4 s   -90..0 dB   DRAG = ORBIT   DOUBLE-CLICK = RESET", bottom, juce::Justification::centredLeft); break;
        case oscilloscope:
            g.drawText ("CH1 LEFT / CH2 RIGHT   20 ms   TRIG +", bottom, juce::Justification::centredLeft); break;
        default:
            if (isArtistic (mode))
                g.drawText ("RMS " + juce::String (f.rmsMeterDb, 1) + " dB   CENTROID " + juce::String ((int) f.centroidHz) + " Hz   CORR "
                            + juce::String (f.correlationMeter, 2), bottom, juce::Justification::centredLeft);
            break;
    }
}
} // namespace xalza
