#include "PluginEditor.h"

using namespace juce;

namespace xazaui
{
LookAndFeel::LookAndFeel()
{
    setColour (Slider::textBoxTextColourId, text);
    setColour (Slider::textBoxOutlineColourId, panelEdge);
    setColour (Slider::textBoxBackgroundColourId, background);
    setColour (Slider::textBoxHighlightColourId, greenDim);
    setColour (TextEditor::backgroundColourId, background);
    setColour (TextEditor::outlineColourId, panelEdge);
    setColour (TextEditor::focusedOutlineColourId, green);
    setColour (Label::textColourId, dim);
    setColour (ComboBox::backgroundColourId, panel);
    setColour (ComboBox::textColourId, text);
    setColour (ComboBox::outlineColourId, panelEdge);
    setColour (ComboBox::arrowColourId, green);
    setColour (PopupMenu::backgroundColourId, panel);
    setColour (PopupMenu::textColourId, text);
    setColour (PopupMenu::highlightedBackgroundColourId, greenDim);
    setColour (ToggleButton::textColourId, text);
}

void LookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float start, float end, Slider&)
{
    const auto bounds = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (6.0f);
    const float r = jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto c = bounds.getCentre();
    const float angle = start + pos * (end - start);
    Path track; track.addCentredArc (c.x, c.y, r - 3, r - 3, 0, start, end, true);
    g.setColour (panelEdge); g.strokePath (track, PathStrokeType (4.0f, PathStrokeType::curved, PathStrokeType::rounded));
    Path value; value.addCentredArc (c.x, c.y, r - 3, r - 3, 0, start, angle, true);
    g.setColour (green); g.strokePath (value, PathStrokeType (4.0f, PathStrokeType::curved, PathStrokeType::rounded));
    g.setColour (panel.brighter (0.08f)); g.fillEllipse (Rectangle<float> (r * 1.3f, r * 1.3f).withCentre (c));
    g.setColour (panelEdge); g.drawEllipse (Rectangle<float> (r * 1.3f, r * 1.3f).withCentre (c), 1.0f);
    const Point<float> tip = c.getPointOnCircumference (r * 0.6f, angle), base = c.getPointOnCircumference (r * 0.25f, angle);
    g.setColour (text); g.drawLine ({ base, tip }, 2.0f);
}

void LookAndFeel::drawToggleButton (Graphics& g, ToggleButton& b, bool highlighted, bool)
{
    auto r = b.getLocalBounds().toFloat().reduced (2.0f);
    const bool on = b.getToggleState();
    g.setColour (on ? greenDim : panel); g.fillRoundedRectangle (r, 3.0f);
    g.setColour (on ? green : (highlighted ? dim : panelEdge)); g.drawRoundedRectangle (r, 3.0f, 1.0f);
    g.setColour (on ? text : dim);
    g.setFont (FontOptions (12.0f, Font::bold));
    g.drawText (b.getButtonText(), r, Justification::centred);
}

void LookAndFeel::drawComboBox (Graphics& g, int w, int h, bool, int, int, int, int, ComboBox&)
{
    auto r = Rectangle<float> (0, 0, (float) w, (float) h).reduced (1.0f);
    g.setColour (panel); g.fillRoundedRectangle (r, 3.0f);
    g.setColour (panelEdge); g.drawRoundedRectangle (r, 3.0f, 1.0f);
    Path arrow; const float ax = (float) w - 12.0f, ay = (float) h * 0.5f;
    arrow.addTriangle (ax - 4, ay - 2, ax + 4, ay - 2, ax, ay + 3);
    g.setColour (green); g.fillPath (arrow);
}
} // namespace xazaui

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
    auto r = getLocalBounds().toFloat();
    g.setColour (background); g.fillRect (r);
    plot = r.withTrimmedLeft (40).withTrimmedBottom (18).withTrimmedTop (4).withTrimmedRight (6);
    g.setFont (FontOptions (10.0f));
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
    g.setColour (green); g.strokePath (avg, PathStrokeType (1.6f));
    g.restoreState();

    g.setColour (dim); g.setFont (FontOptions (10.0f));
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
        g.setColour (text); g.setFont (FontOptions (12.0f, Font::bold));
        g.drawText (String (ro.freqHz, ro.freqHz < 100 ? 2 : 1) + " Hz   " + noteName (ro.freqHz), box.reduced (8, 4).removeFromTop (18).toNearestInt(), Justification::centredLeft);
        g.setColour (green); g.setFont (FontOptions (11.0f));
        g.drawText ("peak " + String (ro.levelDb, 2) + " dBFS (sine level)", box.reduced (8, 4).withTrimmedTop (20).toNearestInt(), Justification::centredLeft);
    }
}

SpectrumAnalyzerEditor::SpectrumAnalyzerEditor (SpectrumAnalyzerProcessor& p) : AudioProcessorEditor (p), proc (p), display (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);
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

    setResizable (true, true);
    setResizeLimits (designW * 6 / 10, designH * 6 / 10, designW * 2, designH * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) designW / designH);
    setSize (designW, designH);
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
    content.setBounds (0, 0, designW, designH);
    content.setTransform (AffineTransform::scale ((float) getWidth() / designW, (float) getHeight() / designH));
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
}

void SpectrumAnalyzerEditor::timerCallback()
{
    const float v = proc.engine.inputPeakDb.load();
    inPk = v >= inPk ? v : jmax (v, inPk - 1.5f);
    display.update (freeze.getToggleState());
    repaint (0, 0, designW, 56);
}

void SpectrumAnalyzerEditor::paint (Graphics& g)
{
    using namespace xazaui;
    g.fillAll (background);
    g.addTransform (content.getTransform());
    g.setColour (text); g.setFont (FontOptions (19.0f, Font::bold));
    g.drawText ("XAZA SPECTRUM ANALYZER", 16, 8, 320, 24, Justification::centredLeft);
    g.setColour (green); g.setFont (FontOptions (10.0f));
    g.drawText ("XAZAINSPAIN AUDIO TECHNOLOGIES", 16, 30, 300, 14, Justification::centredLeft);
    g.setColour (dim); g.setFont (FontOptions (11.0f));
    g.drawText ("FFT analyser  |  audio passes untouched  |  latency 0", 330, 12, 340, 14, Justification::centredLeft);
    g.drawText ("IN " + (inPk <= -119.0f ? String ("-inf") : String (inPk, 1)) + " dBFS peak", 330, 28, 300, 14, Justification::centredLeft);
    g.setColour (panelEdge); g.drawHorizontalLine (56, 0.0f, (float) designW);

    auto box = [&] (Rectangle<int> a, const char* title)
    {
        g.setColour (panel); g.fillRoundedRectangle (a.toFloat(), 4.0f);
        g.setColour (panelEdge); g.drawRoundedRectangle (a.toFloat(), 4.0f, 1.0f);
        g.setColour (dim); g.setFont (FontOptions (12.0f, Font::bold));
        g.drawText (title, a.reduced (12, 6).removeFromTop (16), Justification::centredLeft);
    };
    box (dispBox, "SPECTRUM");
    box (ctlBox, "ANALYSIS");
    g.setFont (FontOptions (11.0f, Font::bold)); g.setColour (dim.brighter (0.4f));
    for (auto& cb : combos) g.drawText (cb.name, cb.c.getBounds().withHeight (16).translated (0, -18), Justification::centredLeft);
    for (auto& kn : knobs) g.drawText (kn.name, kn.s.getBounds().withHeight (16).translated (0, -16), Justification::centred);
}
