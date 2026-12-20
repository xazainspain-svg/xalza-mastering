// XazaDSP Core - parameter smoothing (click-free automation).
#pragma once
#include "Common.h"

namespace xaza::dsp
{
/** Linear ramp to the target over a fixed time. Exact arrival (no asymptotic tail),
    so a constant parameter costs nothing and two instances stay sample-identical. */
class LinearSmoother
{
public:
    void prepare (double sampleRate, double rampSeconds, double initial) noexcept
    {
        rampLen = std::max (1, (int) std::lround (sampleRate * rampSeconds));
        current = target = initial;
        remaining = 0;
    }
    void setTarget (double t) noexcept
    {
        if (! (t < target || t > target)) return;   // unchanged (exact compare without -Wfloat-equal)
        target = t;
        remaining = rampLen;
        step = (target - current) / rampLen;
    }
    void snap (double v) noexcept { current = target = v; remaining = 0; }
    double next() noexcept
    {
        if (remaining > 0)
        {
            current = --remaining == 0 ? target : current + step;
        }
        return current;
    }
    bool isSmoothing() const noexcept { return remaining > 0; }
    double getTarget() const noexcept { return target; }
    double getCurrent() const noexcept { return current; }

private:
    double current = 0.0, target = 0.0, step = 0.0;
    int rampLen = 1, remaining = 0;
};

/** Ramp in the dB domain for gains (perceptually even), output is linear gain. */
class GainSmoother
{
public:
    void prepare (double sampleRate, double rampSeconds, double initialDb) noexcept { s.prepare (sampleRate, rampSeconds, initialDb); cached = dbToGain (initialDb); }
    void setTargetDb (double db) noexcept { s.setTarget (db); }
    void snapDb (double db) noexcept { s.snap (db); cached = dbToGain (db); }
    double next() noexcept
    {
        if (s.isSmoothing()) cached = dbToGain (s.next());
        return cached;
    }
private:
    LinearSmoother s;
    double cached = 1.0;
};

/** Exponential smoother (one pole), for meters and control signals. */
class OnePoleSmoother
{
public:
    void prepare (double sampleRate, double seconds, double initial = 0.0) noexcept { a = timeConstantCoeff (seconds, sampleRate); y = initial; }
    double process (double x) noexcept { y = x + a * (y - x); return y; }
    void reset (double v = 0.0) noexcept { y = v; }
    double value() const noexcept { return y; }
private:
    double a = 0.0, y = 0.0;
};
} // namespace xaza::dsp
