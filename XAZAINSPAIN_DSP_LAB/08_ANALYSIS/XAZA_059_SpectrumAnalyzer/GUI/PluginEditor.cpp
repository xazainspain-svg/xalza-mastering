#include "PluginEditor.h"

using namespace juce;


namespace
{
constexpr double fMin = 20.0, fMax = 20000.0;
const double fracs[] = { 0.0, 24.0, 12.0, 6.0, 3.0, 1.0 };
const double ranges[] = { 60.0, 90.0, 120.0 };
const int sizes[] = { 4096, 8192, 16384, 32768 };
String noteName (double f)
{
    static const char* n[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    const double m = 69.0 + 12.0 * std::log2 (f / 440.0);
    const int k = (int) std::lround (m);
    const int cents = (int) std::lround ((m - k) * 100.0);
    return String (n[((k % 12) + 12) % 12]) + String (k / 12 - 1) + (cents >= 0 ? " +" : " ") + String (cents) + " ct";
}
} // namespace

float SpectrumDisplay::xOf (double f) const noexcept { return plot.getX() + plot.getWidth() * (float) (std::log (f / fMin) / std::log (fMax / fMin)); }
double SpectrumDisplay::fOf (float x) const noexcept { return fMin * std::pow (fMax / fMin, (double) ((x - plot.getX()) / plot.getWidth())); }
float SpectrumDisplay::yOf (double db) const noexcept { return plot.getY() + plot.getHeight() * (float) jlimit (0.0, 1.0, -db / rangeDb); }

void SpectrumDisplay::update (bool frozen)
{
    auto v = [this] (const char* id) { return proc.state.getRawParameterValue (id)->load(); };
    const int N = sizes[jlimit (0, 3, (int) v ("fft"))];
    const double rate = proc.engine.sampleRate.load();
    if (N != fftN || ! xaza::dsp::exactlyEqual (rate, fs)) { fftN = N; fs = rate; an.prepare (fs, fftN); }
    an.setChannel ((xaza::spec::Channel) jlimit (0, 4, (int) v ("channel")));
    an.setAverageMs (v ("average"));
    octFrac = fracs[jlimit (0, 5, (int) v ("smoothing"))];
    slope = v ("slope");
    rangeDb = ranges[jlimit (0, 2, (int) v ("range"))];
    showPeak = v ("peakhold") > 0.5f;
    showLong = v ("longterm") > 0.5f;
    proc.engine.capture.read ([this, frozen] (const float* l, const float* r, int n) { if (! frozen) an.push (l, r, n); });
    repaint();
}

void SpectrumDisplay::mouseMove (const MouseEvent& e) { cursorX = e.position.x; repaint(); }

void SpectrumDisplay::paint (Graphics& g)
{
    using namespace xazaui;
    XAZA_SCREEN;
    auto r = getLocalBounds().toFloat();
    xazaui::screenFill (g, r);
    plot = r.withTrimmedLeft (40).withTrimmedBottom (18).withTrimmedTop (4).withTrimmedRight (6);
    g.setFont (xazaui::uiFont (10.0f));
    for (double f : { 20.0, 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0, 20000.0 })
    {
        const float x = xOf (f);
        g.setColour (panelEdge); g.drawVerticalLine ((int) x, plot.getY(), plot.getBottom());
        g.setColour (dim); g.drawText (f >= 1000.0 ? String (roundToInt (f / 1000.0)) + "k" : String (roundToInt (f)), (int) jmin (x - 20.0f, plot.getRight() - 40.0f), (int) plot.getBottom() + 3, 40, 12, f > 15000.0 ? Justification::centredRight : Justification::centred);
    }
    for (double d = 0.0; d >= -rangeDb; d -= (rangeDb > 60.0 ? 12.0 : 6.0))
    {
        const float y = yOf (d);
        g.setColour (panelEdge.withAlpha (d > -0.5 ? 1.0f : 0.6f)); g.drawHorizontalLine ((int) y, plot.getX(), plot.getRight());
        g.setColour (dim); g.drawText (String ((int) d), 0, (int) y - 6, 34, 12, Justification::centredRight);
    }
    if (fftN == 0) return;
    using C = xaza::spec::Analyzer::Curve;
    const int pts = jmax (64, (int) plot.getWidth() / 2);
    auto curve = [&] (C which)
    {
        Path p;
        for (int i = 0; i <= pts; ++i)
        {
            const double t = (double) i / pts, f = fMin * std::pow (fMax / fMin, t);
            const double step = std::pow (fMax / fMin, 0.5 / pts);
            const double db = an.level (which, f, octFrac, slope, f / step, f * step);
            const float x = plot.getX() + plot.getWidth() * (float) t, y = yOf (db);
            if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
        }
        return p;
    };
    g.saveState(); g.reduceClipRegion (plot.toNearestInt());
    if (showLong) { g.setColour (warn.withAlpha (0.9f)); g.strokePath (curve (C::Integrated), PathStrokeType (1.6f)); }
    if (showPeak) { g.setColour (text.withAlpha (0.45f)); g.strokePath (curve (C::Peak), PathStrokeType (1.0f)); }
    auto avg = curve (C::Average);
    Path fill (avg); fill.lineTo (plot.getRight(), plot.getBottom()); fill.lineTo (plot.getX(), plot.getBottom()); fill.closeSubPath();
    g.setGradientFill (ColourGradient (green.withAlpha (0.35f), 0, plot.getY(), green.withAlpha (0.04f), 0, plot.getBottom(), false));
    g.fillPath (fill);
    xazaui::strokeTrace (g, avg, green, 1.6f);
    g.restoreState();

    g.setColour (dim); g.setFont (xazaui::uiFont (10.0f));
    const double binHz = fs / fftN;
    g.drawText ("FFT " + String (fftN) + "  |  " + String (binHz, 2) + " Hz/bin  |  window " + String (roundToInt (1000.0 * fftN / fs)) + " ms  |  slope "
                + String (slope, 1) + " dB/oct @ 1 kHz", plot.reduced (8, 4).toNearestInt(), Justification::bottomRight);
    if (cursorX >= plot.getX() && cursorX <= plot.getRight())
    {
        const double f = fOf (cursorX);
        const auto ro = an.peakNear (f, jmax (2, (int) std::ceil (f * 0.03 / binHz)));
        const double tilt = slope * std::log2 (jmax (1.0, ro.freqHz) / 1000.0);
        g.setColour (text.withAlpha (0.5f)); g.drawVerticalLine ((int) cursorX, plot.getY(), plot.getBottom());
        const float px = xOf (jlimit (fMin, fMax, ro.freqHz)), py = yOf (ro.levelDb + tilt);
        g.setColour (text); g.fillEllipse (px - 3, py - 3, 6, 6);
        auto box = Rectangle<float> (cursorX + 10, plot.getY() + 8, 190, 46);
        if (box.getRight() > plot.getRight()) box.setX (cursorX - 200);
        g.setColour (panel.withAlpha (0.92f)); g.fillRoundedRectangle (box, 3); g.setColour (panelEdge); g.drawRoundedRectangle (box, 3, 1);
        g.setColour (text); g.setFont (xazaui::uiFont (12.0f, Font::bold));
        g.drawText (String (ro.freqHz, ro.freqHz < 100 ? 2 : 1) + " Hz   " + noteName (ro.freqHz), box.reduced (8, 4).removeFromTop (18).toNearestInt(), Justification::centredLeft);
        g.setColour (green); g.setFont (xazaui::uiFont (11.0f));
        g.drawText ("peak " + String (ro.levelDb, 2) + " dBFS (sine level)", box.reduced (8, 4).withTrimmedTop (20).toNearestInt(), Justification::centredLeft);
    }
}

SpectrumAnalyzerEditor::SpectrumAnalyzerEditor (SpectrumAnalyzerProcessor& p) : AudioProcessorEditor (p), proc (p), display (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);
    content.addAndMakeVisible (visual);
    content.addAndMakeVisible (assist);
    content.addAndMakeVisible (display);
    display.setTooltip ("Move the mouse for the nearest peak (frequency, note, sine level). Double-click resets the peak hold.");

    preset.setTextWhenNothingSelected ("Presets");
    int id = 1; for (const auto& f : SpectrumAnalyzerProcessor::factoryPresets()) preset.addItem (f.name, id++);
    preset.onChange = [this] { proc.applyFactoryPreset (preset.getSelectedId() - 1); };
    content.addAndMakeVisible (preset);

    const char* cids[] = { "fft", "smoothing", "channel", "range" };
    const char* cnames[] = { "FFT SIZE", "SMOOTHING", "CHANNEL", "RANGE" };
    const char* ctips[] = { "Window length: larger = finer frequency resolution, slower time response.", "Fractional-octave smoothing of the displayed curves (power average).",
                            "Signal analysed: Mid (L+R)/2, Side (L-R)/2, Left, Right, or the larger of L and R per bin.", "Vertical range below 0 dBFS." };
    for (size_t k = 0; k < combos.size(); ++k)
    {
        auto& cb = combos[k];
        cb.name = cnames[k];
        cb.c.addItemList (proc.state.getParameter (cids[k])->getAllValueStrings(), 1);
        cb.att = std::make_unique<ComboAtt> (proc.state, cids[k], cb.c);
        cb.c.setTooltip (ctips[k]);
        content.addAndMakeVisible (cb.c);
    }
    const char* ids[] = { "average", "slope" };
    const char* names[] = { "AVERAGE", "SLOPE" };
    const char* tips[] = { "Exponential averaging time of the main curve (0 = each frame).", "Display tilt in dB per octave around 1 kHz (4.5 makes typical mixes look flat; 3 makes pink noise flat)." };
    for (size_t k = 0; k < knobs.size(); ++k)
    {
        auto& kn = knobs[k];
        kn.name = names[k];
        kn.s.setTextBoxStyle (Slider::TextBoxBelow, false, 74, 18);
        kn.s.setTooltip (tips[k]);
        kn.att = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.state, ids[k], kn.s);
        content.addAndMakeVisible (kn.s);
    }
    peakAtt = std::make_unique<ButtonAtt> (proc.state, "peakhold", peakHold);
    longAtt = std::make_unique<ButtonAtt> (proc.state, "longterm", longTerm);
    peakHold.setTooltip ("Show the maximum of the averaged curve since the last reset.");
    longTerm.setTooltip ("Show the long-term average (mean power of every frame since the last reset).");
    freeze.setTooltip ("Stop updating the display (audio still passes untouched).");
    resetPeak.onClick = [this] { display.resetPeak(); };
    resetLong.onClick = [this] { display.resetLongTerm(); };
    for (Component* c : { (Component*) &peakHold, (Component*) &longTerm, (Component*) &freeze, (Component*) &resetPeak, (Component*) &resetLong })
        content.addAndMakeVisible (c);

    content.sendLookAndFeelChange();   // value boxes are created before the skin is known
    setResizable (true, true);
    setResizeLimits (fullW * 6 / 10, fullH * 6 / 10, fullW * 2, fullH * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) fullW / fullH);
    setSize (fullW, fullH);
    display.update (false);
    startTimerHz (30);
}

SpectrumAnalyzerEditor::~SpectrumAnalyzerEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void SpectrumAnalyzerEditor::resized()
{
    content.setBounds (0, 0, fullW, fullH);
    assist.setBounds ({});   // not part of the arrangement
    content.setTransform (AffineTransform::scale ((float) getWidth() / fullW, (float) getHeight() / fullH));
    auto header = Rectangle<int> (0, 0, designW, 56).reduced (16, 14);
    preset.setBounds (header.removeFromRight (220));
    header.removeFromRight (12);
    freeze.setBounds (header.removeFromRight (100));

    auto body = Rectangle<int> (0, 56, designW, designH - 56).reduced (16, 12);
    ctlBox = body.removeFromBottom (120);
    body.removeFromBottom (12);
    dispBox = body;
    display.setBounds (dispBox.reduced (10).withTrimmedTop (18));
    auto c = ctlBox.reduced (12, 10).withTrimmedTop (18);
    for (auto& cb : combos) { auto col = c.removeFromLeft (130); col.removeFromTop (18); cb.c.setBounds (col.removeFromTop (26).reduced (4, 0)); }
    c.removeFromLeft (10);
    for (auto& kn : knobs) { auto col = c.removeFromLeft (100); col.removeFromTop (16); kn.s.setBounds (col); }
    c.removeFromLeft (10);
    auto t1 = c.removeFromLeft (130), t2 = c.removeFromLeft (170);
    peakHold.setBounds (t1.removeFromTop (30).reduced (2)); t1.removeFromTop (6); longTerm.setBounds (t1.removeFromTop (30).reduced (2));
    resetPeak.setBounds (t2.removeFromTop (30).reduced (2)); t2.removeFromTop (6); resetLong.setBounds (t2.removeFromTop (30).reduced (2));
    visual.place (content, Rectangle<int> (0, 56, designW, designH - 56).reduced (16, 12), { &dispBox, &ctlBox });
    assist.place (16, fullH - assist.height, fullW - 32);
}

void SpectrumAnalyzerEditor::timerCallback()
{
    const float v = proc.engine.inputPeakDb.load();
    inPk = v >= inPk ? v : jmax (v, inPk - 1.5f);
    display.update (freeze.getToggleState());
    repaint (0, 0, fullW, 56);
}

void SpectrumAnalyzerEditor::paint (Graphics& g)
{
    using namespace xazaui;
    g.addTransform (content.getTransform());
    lnf.paintFace (g, content, fullW, fullH, 330);
    g.setColour (faceInk); g.setFont (xazaui::uiFont (11.0f));
    g.drawText ("FFT analyser  |  audio passes untouched  |  latency 0", 330, 12, 340, 14, Justification::centredLeft);
    g.drawText ("IN " + (inPk <= -119.0f ? String ("-inf") : String (inPk, 1)) + " dBFS peak", 330, 28, 300, 14, Justification::centredLeft);

    auto box = [&] (Rectangle<int> a, const char* title)
    {
        panelBox (g, a, title);
    };
    box (dispBox, "SPECTRUM");
    box (ctlBox, "ANALYSIS");
    g.setFont (xazaui::uiFont (11.0f, Font::bold)); g.setColour (dim);
    for (auto& cb : combos) g.drawText (cb.name, cb.c.getBounds().withHeight (16).translated (0, -18), Justification::centredLeft);
    for (auto& kn : knobs) g.drawText (kn.name, kn.s.getBounds().withHeight (16).translated (0, -16), Justification::centred);
}
