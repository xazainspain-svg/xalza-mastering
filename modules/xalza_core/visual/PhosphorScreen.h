#pragma once

namespace xalza
{
/** How the CRT looks. All 0..1 unless stated. */
struct CrtLook
{
    float persistence = 0.5f;   // phosphor decay time: 0 = none .. 1 = ~2.5 s
    float brightness = 0.6f;
    float contrast = 0.5f;
    float glow = 0.5f;          // bloom around the beam
    float curvature = 0.35f;    // barrel distortion of the tube
    float scanlines = 0.35f;
    bool grid = true;
    int gridDivX = 10, gridDivY = 8;
};

/** Software model of a monochrome vector CRT.
    Beam strokes add energy to a float phosphor buffer; every frame the buffer decays (persistence),
    then resolve() tone-maps it to green, adds bloom, the graticule, scanlines, tube curvature and
    vignette. Runs on the UI thread; no allocation after setSize(). */
class PhosphorScreen
{
public:
    void setSize (int w, int h);
    int getWidth() const noexcept  { return width; }
    int getHeight() const noexcept { return height; }

    void clear();
    /** Fade the phosphor. dt in seconds. */
    void decay (float persistence01, float dt);

    /** Antialiased beam stroke in pixel coordinates. Energy is spread along the length,
        so long fast strokes are dimmer, like a real beam. */
    void line (float x0, float y0, float x1, float y1, float intensity) noexcept;
    void point (float x, float y, float intensity) noexcept;
    /** Directly add energy to one pixel row (used by the spectrogram). */
    float* row (int y) noexcept   { return buffer.data() + (size_t) y * (size_t) width; }
    /** Scroll the phosphor left by n pixels (spectrogram, waveform history). */
    void scrollLeft (int n) noexcept;

    /** Auto-exposure for generative scenes: if the brightest ~10 % of lit phosphor holds more
        energy than target, scale the whole buffer down (keeps detail instead of a solid blob). */
    void limitExposure (float target) noexcept;

    /** Render to an ARGB image of the same size. */
    void resolve (juce::Image& out, const CrtLook& look);

private:
    void splat (float x, float y, float v) noexcept;
    void buildRemap (float curvature);

    int width = 0, height = 0, smallW = 0, smallH = 0;
    std::vector<float> buffer, bloom, temp, samples;
    std::vector<int> remap;            // output pixel -> source pixel (or -1 outside the tube)
    std::vector<float> shade;          // vignette * scanline per output pixel
    std::vector<uint8_t> gridMask;     // graticule intensity per source pixel
    float remapCurvature = -1.0f, remapScan = -1.0f;
    bool remapGrid = false;
    int remapDivX = 0, remapDivY = 0;
    CrtLook lastLook;
};
} // namespace xalza
