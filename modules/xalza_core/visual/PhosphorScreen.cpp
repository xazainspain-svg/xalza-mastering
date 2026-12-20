namespace xalza
{
void PhosphorScreen::setSize (int w, int h)
{
    w = juce::jmax (8, w);
    h = juce::jmax (8, h);
    if (w == width && h == height)
        return;
    width = w;
    height = h;
    smallW = juce::jmax (2, w / 4);
    smallH = juce::jmax (2, h / 4);
    buffer.assign ((size_t) (w * h), 0.0f);
    bloom.assign ((size_t) (smallW * smallH), 0.0f);
    temp.assign ((size_t) (smallW * smallH), 0.0f);
    remap.assign ((size_t) (w * h), -1);
    samples.reserve ((size_t) (w * h / 7 + 1));
    shade.assign ((size_t) (w * h), 1.0f);
    gridMask.assign ((size_t) (w * h), 0);
    remapCurvature = -1.0f;
}

void PhosphorScreen::clear()
{
    std::fill (buffer.begin(), buffer.end(), 0.0f);
}

void PhosphorScreen::decay (float persistence01, float dt)
{
    if (persistence01 <= 0.001f)
    {
        clear();
        return;
    }
    const auto tau = 0.015f * std::pow (170.0f, persistence01);   // 15 ms .. 2.5 s
    const auto k = std::exp (-dt / tau);
    juce::FloatVectorOperations::multiply (buffer.data(), k, (int) buffer.size());
}

void PhosphorScreen::splat (float x, float y, float v) noexcept
{
    const auto xi = (int) std::floor (x), yi = (int) std::floor (y);
    if (xi < 0 || yi < 0 || xi >= width - 1 || yi >= height - 1)
        return;
    const auto fx = x - (float) xi, fy = y - (float) yi;
    auto* p = buffer.data() + (size_t) yi * (size_t) width + (size_t) xi;
    p[0] += v * (1.0f - fx) * (1.0f - fy);
    p[1] += v * fx * (1.0f - fy);
    p[width] += v * (1.0f - fx) * fy;
    p[width + 1] += v * fx * fy;
}

void PhosphorScreen::line (float x0, float y0, float x1, float y1, float intensity) noexcept
{
    const auto dx = x1 - x0, dy = y1 - y0;
    const auto len = std::sqrt (dx * dx + dy * dy);
    const auto steps = juce::jlimit (1, 4096, (int) std::ceil (len * 1.5f));
    const auto v = intensity / 1.5f;
    for (int i = 0; i <= steps; ++i)
    {
        const auto t = (float) i / (float) steps;
        splat (x0 + dx * t, y0 + dy * t, v);
    }
}

void PhosphorScreen::limitExposure (float target) noexcept
{
    samples.clear();
    for (size_t i = 0; i < buffer.size(); i += 7)
        if (buffer[i] > 0.02f && samples.size() < samples.capacity())
            samples.push_back (buffer[i]);
    if (samples.size() < 32)
        return;
    const auto nth = samples.begin() + (std::ptrdiff_t) (samples.size() * 9 / 10);
    std::nth_element (samples.begin(), nth, samples.end());
    if (*nth > target)
        juce::FloatVectorOperations::multiply (buffer.data(), target / *nth, (int) buffer.size());
}

void PhosphorScreen::point (float x, float y, float intensity) noexcept
{
    splat (x, y, intensity);
}

void PhosphorScreen::scrollLeft (int n) noexcept
{
    n = juce::jlimit (0, width, n);
    if (n == 0) return;
    for (int y = 0; y < height; ++y)
    {
        auto* r = row (y);
        std::memmove (r, r + n, sizeof (float) * (size_t) (width - n));
        std::fill (r + width - n, r + width, 0.0f);
    }
}

void PhosphorScreen::buildRemap (float curvature)
{
    const auto k = curvature * 0.22f;
    const auto aspect = (float) width / (float) height;
    for (int y = 0; y < height; ++y)
        for (int x = 0; x < width; ++x)
        {
            // normalised coords, aspect-corrected so the tube bulges evenly
            auto u = ((float) x + 0.5f) / (float) width * 2.0f - 1.0f;
            auto v = ((float) y + 0.5f) / (float) height * 2.0f - 1.0f;
            const auto r2 = (u * u) * (aspect / (aspect + 1.0f)) + (v * v) / (aspect + 1.0f) * 1.0f;
            const auto scale = 1.0f + k * r2;
            u *= scale; v *= scale;
            const auto sx = (int) ((u + 1.0f) * 0.5f * (float) width);
            const auto sy = (int) ((v + 1.0f) * 0.5f * (float) height);
            const auto idx = (size_t) y * (size_t) width + (size_t) x;
            remap[idx] = (sx < 0 || sy < 0 || sx >= width || sy >= height) ? -1 : sy * width + sx;

            const auto vig = colours::flatFinish ? 1.0f : 1.0f - 0.45f * (u * u * 0.6f + v * v * 0.8f) * (u * u * 0.6f + v * v * 0.8f);
            const auto scan = (y % 3 == 2) ? 1.0f - lastLook.scanlines * 0.55f : 1.0f;
            shade[idx] = juce::jmax (0.0f, vig) * scan;
        }

    // graticule in source space: major divisions, centre cross with ticks
    std::fill (gridMask.begin(), gridMask.end(), (uint8_t) 0);
    if (lastLook.grid)
    {
        const auto divX = juce::jmax (1, lastLook.gridDivX), divY = juce::jmax (1, lastLook.gridDivY);
        for (int i = 0; i <= divX; ++i)
        {
            const auto x = juce::jlimit (0, width - 1, (int) std::round ((float) i * (float) (width - 1) / (float) divX));
            for (int y = 0; y < height; ++y)
                gridMask[(size_t) y * (size_t) width + (size_t) x] = (y % 2 == 0) ? 200 : 120;
        }
        for (int j = 0; j <= divY; ++j)
        {
            const auto y = juce::jlimit (0, height - 1, (int) std::round ((float) j * (float) (height - 1) / (float) divY));
            for (int x = 0; x < width; ++x)
                gridMask[(size_t) y * (size_t) width + (size_t) x] = (x % 2 == 0) ? 200 : 120;
        }
        const auto cx = width / 2, cy = height / 2;
        const auto minor = 5;
        for (int i = 0; i <= divX * minor; ++i)
        {
            const auto x = juce::jlimit (0, width - 1, (int) std::round ((float) i * (float) (width - 1) / (float) (divX * minor)));
            for (int d = -3; d <= 3; ++d)
                gridMask[(size_t) juce::jlimit (0, height - 1, cy + d) * (size_t) width + (size_t) x] = 255;
        }
        for (int j = 0; j <= divY * minor; ++j)
        {
            const auto y = juce::jlimit (0, height - 1, (int) std::round ((float) j * (float) (height - 1) / (float) (divY * minor)));
            for (int d = -3; d <= 3; ++d)
                gridMask[(size_t) y * (size_t) width + (size_t) juce::jlimit (0, width - 1, cx + d)] = 255;
        }
    }
    remapCurvature = curvature;
    remapScan = lastLook.scanlines;
    remapGrid = lastLook.grid;
    remapDivX = lastLook.gridDivX;
    remapDivY = lastLook.gridDivY;
}

void PhosphorScreen::resolve (juce::Image& out, const CrtLook& look)
{
    if (! out.isValid() || out.getWidth() != width || out.getHeight() != height)
        out = juce::Image (juce::Image::ARGB, width, height, true);

    lastLook = look;
    if (std::abs (remapCurvature - look.curvature) > 1.0e-3f || std::abs (remapScan - look.scanlines) > 1.0e-3f
        || remapGrid != look.grid || remapDivX != look.gridDivX || remapDivY != look.gridDivY)
        buildRemap (look.curvature);

    // bloom: 4x downsample + two box blurs
    std::fill (bloom.begin(), bloom.end(), 0.0f);
    for (int y = 0; y < smallH * 4 && y < height; ++y)
    {
        const auto* src = buffer.data() + (size_t) y * (size_t) width;
        auto* dst = bloom.data() + (size_t) (y / 4) * (size_t) smallW;
        for (int x = 0; x < smallW * 4 && x < width; ++x)
            dst[x / 4] += src[x] * (1.0f / 16.0f);
    }
    for (int pass = 0; pass < 2; ++pass)
    {
        for (int y = 0; y < smallH; ++y)        // horizontal
            for (int x = 0; x < smallW; ++x)
            {
                float s = 0; int c = 0;
                for (int d = -2; d <= 2; ++d)
                    if (x + d >= 0 && x + d < smallW) { s += bloom[(size_t) (y * smallW + x + d)]; ++c; }
                temp[(size_t) (y * smallW + x)] = s / (float) c;
            }
        for (int y = 0; y < smallH; ++y)        // vertical
            for (int x = 0; x < smallW; ++x)
            {
                float s = 0; int c = 0;
                for (int d = -2; d <= 2; ++d)
                    if (y + d >= 0 && y + d < smallH) { s += temp[(size_t) ((y + d) * smallW + x)]; ++c; }
                bloom[(size_t) (y * smallW + x)] = s / (float) c;
            }
    }

    const auto bg = colours::crtBlack, gridC = colours::crtGrid, core = colours::phosphor;
    const auto mid = colours::green.darker (0.35f);
    const auto exposure = 0.8f + 2.4f * look.brightness;
    const auto gamma = 0.9f + look.contrast * 1.4f;   // higher contrast = darker faint trails, crisper beam
    const auto glowAmt = look.glow * 1.5f;

    juce::Image::BitmapData bd (out, juce::Image::BitmapData::writeOnly);
    for (int y = 0; y < height; ++y)
    {
        auto* px = bd.getLinePointer (y);
        for (int x = 0; x < width; ++x)
        {
            const auto idx = (size_t) y * (size_t) width + (size_t) x;
            const auto src = remap[idx];
            float r = 0, g = 0, b = 0;
            if (src >= 0)
            {
                const auto sx = src % width, sy = src / width;
                const auto bl = bloom[(size_t) (juce::jmin (sy / 4, smallH - 1) * smallW + juce::jmin (sx / 4, smallW - 1))];
                const auto e = buffer[(size_t) src] + bl * glowAmt;
                auto t = 1.0f - std::exp (-e * exposure);
                t = std::pow (t, gamma);
                const auto gm = gridMask[(size_t) src] / 255.0f;

                // dark -> green -> pale phosphor core (still monochrome)
                const auto c1 = juce::jmin (1.0f, t * 1.4f), c2 = juce::jmax (0.0f, t * 1.4f - 0.4f) / 1.0f;
                r = bg.getFloatRed() + (mid.getFloatRed() - bg.getFloatRed()) * c1 + (core.getFloatRed() - mid.getFloatRed()) * c2;
                g = bg.getFloatGreen() + (mid.getFloatGreen() - bg.getFloatGreen()) * c1 + (core.getFloatGreen() - mid.getFloatGreen()) * c2;
                b = bg.getFloatBlue() + (mid.getFloatBlue() - bg.getFloatBlue()) * c1 + (core.getFloatBlue() - mid.getFloatBlue()) * c2;
                r += gridC.getFloatRed() * gm * 0.9f;
                g += gridC.getFloatGreen() * gm * 0.9f;
                b += gridC.getFloatBlue() * gm * 0.9f;
                const auto s = shade[idx];
                r *= s; g *= s; b *= s;
            }
            auto* p = reinterpret_cast<juce::PixelARGB*> (px + x * bd.pixelStride);
            p->setARGB (255, (juce::uint8) juce::jlimit (0, 255, (int) (r * 255.0f)),
                             (juce::uint8) juce::jlimit (0, 255, (int) (g * 255.0f)),
                             (juce::uint8) juce::jlimit (0, 255, (int) (b * 255.0f)));
        }
    }
}
} // namespace xalza
