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
using namespace xaza::mcal;
const juce::Colour measColour (0xffe0b341), resultColour (0xff4fb3e8);
}

using namespace juce;

void CurveView::update()
{
    const auto p = proc.readParams();
    const auto m = proc.measurementCopy();
    const double fs = proc.sampleRateForUi();
    const double hz0 = m.empty() ? 0.0 : m.front().hz + m.back().hz + m[m.size() / 2].db;
    if (hasLast && sameDesign (p, last) && (int) m.size() == lastPoints && exactlyEqual (hz0, lastHz0) && exactlyEqual (fs, lastFs)) return;
    hasLast = true; last = p; lastPoints = (int) m.size(); lastHz0 = hz0; lastFs = fs;
    const int G = gridSize (fs);
    meas.assign ((size_t) G, 0.0); work.assign ((size_t) (2 * G), 0.0);
    haveMeas = ! m.empty();
    smoothedMeasurementDb (m, p.smoothing, fs, meas.data(), work.data());
    designCorrectionDb (m, p, fs, corr, work);
    repaint();
}

void CurveView::paint (Graphics& g)
{
    using namespace xazaui;
    const auto all = getLocalBounds().toFloat();
    g.setColour (panel); g.fillRoundedRectangle (all, 4.0f);
    g.setColour (panelEdge); g.drawRoundedRectangle (all, 4.0f, 1.0f);
    auto area = all.reduced (14.0f, 10.0f);
    g.setColour (dim); g.setFont (FontOptions (11.0f, Font::bold));
    auto title = area.removeFromTop (16);
    g.drawText ("RESPONSE (dB, normalised to the 200 Hz - 2 kHz mean)", title.toNearestInt(), Justification::centredLeft);
    const std::pair<Colour, const char*> legend[] = { { measColour, "MEASURED" }, { text, "TARGET" }, { green, "CORRECTION" }, { resultColour, "RESULT" } };
    float lx = title.getRight() - 4.0f * 100.0f;
    for (const auto& [col, name] : legend)
    {
        g.setColour (col); g.fillRect (lx, title.getCentreY() - 1.0f, 14.0f, 3.0f);
        g.setColour (dim); g.drawText (name, (int) lx + 18, (int) title.getY(), 80, 16, Justification::centredLeft);
        lx += 100.0f;
    }
    auto plot = area.reduced (30.0f, 4.0f).withTrimmedBottom (14.0f);
    g.setColour (background); g.fillRect (plot);
    const double fLo = 20.0, fHi = 20000.0, range = 18.0;
    auto fx = [&] (double f) { return plot.getX() + plot.getWidth() * (float) (std::log (f / fLo) / std::log (fHi / fLo)); };
    auto dy = [&] (double db) { return jmap ((float) jlimit (-range, range, db), (float) range, (float) -range, plot.getY(), plot.getBottom()); };
    g.setFont (FontOptions (10.0f));
    for (double db = -18; db <= 18; db += 6)
    {
        g.setColour (db == 0 ? panelEdge.brighter (0.3f) : panelEdge); g.drawHorizontalLine ((int) dy (db), plot.getX(), plot.getRight());
        g.setColour (dim.withAlpha (0.7f)); g.drawText ((db > 0 ? "+" : "") + String ((int) db), (int) plot.getX() - 30, (int) dy (db) - 6, 26, 12, Justification::centredRight);
    }
    for (double f : { 20.0, 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0, 20000.0 })
    {
        g.setColour (panelEdge); g.drawVerticalLine ((int) fx (f), plot.getY(), plot.getBottom());
        g.setColour (dim.withAlpha (0.7f));
        g.drawText (f >= 1000 ? String ((int) (f / 1000)) + "k" : String ((int) f), (int) fx (f) - 20, (int) plot.getBottom() + 2, 40, 12, Justification::centred);
    }
    const auto p = last;
    // low/high limits
    g.setColour (dim.withAlpha (0.12f));
    g.fillRect (Rectangle<float>::leftTopRightBottom (plot.getX(), plot.getY(), fx (jmax (fLo, p.lowHz)), plot.getBottom()));
    g.fillRect (Rectangle<float>::leftTopRightBottom (fx (jmin (fHi, p.highHz)), plot.getY(), plot.getRight(), plot.getBottom()));
    if (corr.empty()) return;
    auto curvePath = [&] (auto value)
    {
        Path pa; bool first = true;
        for (int x = 0; x <= (int) plot.getWidth(); x += 2)
        {
            const double f = fLo * std::pow (fHi / fLo, x / (double) plot.getWidth());
            const float y = dy (value (f));
            if (first) { pa.startNewSubPath (plot.getX() + (float) x, y); first = false; } else pa.lineTo (plot.getX() + (float) x, y);
        }
        return pa;
    };
    g.saveState(); g.reduceClipRegion (plot.toNearestInt());
    Path target = curvePath ([&] (double f) { return p.tiltDbOct * std::log2 (f / 1000.0); });
    float dashes[] = { 6.0f, 4.0f };
    Path dashed; PathStrokeType (1.2f).createDashedStroke (dashed, target, dashes, 2);
    g.setColour (text.withAlpha (0.7f)); g.fillPath (dashed);
    g.setColour (green); g.strokePath (curvePath ([&] (double f) { return correctionAt (corr, f); }), PathStrokeType (2.0f));
    if (haveMeas)
    {
        g.setColour (measColour); g.strokePath (curvePath ([&] (double f) { return correctionAt (meas, f); }), PathStrokeType (1.6f));
        g.setColour (resultColour); g.strokePath (curvePath ([&] (double f) { return correctionAt (meas, f) + correctionAt (corr, f); }), PathStrokeType (1.8f));
    }
    else
    {
        g.setColour (dim); g.setFont (FontOptions (13.0f, Font::bold));
        g.drawText ("No measurement loaded: LOAD MEASUREMENT reads a text file of \"frequency dB\" lines (exported by your measurement software).",
                    plot.reduced (20).toNearestInt(), Justification::centred);
    }
    g.restoreState();
}

MonitorCalibratorEditor::MonitorCalibratorEditor (MonitorCalibratorProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);
    content.addAndMakeVisible (curve);
    setupKnob (amount, "AMOUNT", "How much of the correction is applied (0-100 %).", "amount", xazaui::green);
    setupKnob (maxBoost, "MAX BOOST", "Largest boost allowed (dips from room cancellations should not be filled; 0-12 dB).", "maxboost", xazaui::green);
    setupKnob (maxCut, "MAX CUT", "Largest cut allowed (0-24 dB).", "maxcut", xazaui::green);
    setupKnob (tilt, "TILT", "Target slope around 1 kHz (dB per octave). 0 = flat target.", "tilt", measColour);
    setupKnob (low, "LOW LIMIT", "No correction below this frequency (faded over 1/3 octave).", "low", resultColour);
    setupKnob (high, "HIGH LIMIT", "No correction above this frequency (faded over 1/3 octave).", "high", resultColour);
    setupChoice (smoothing, "SMOOTHING", "Fractional-octave smoothing of the measurement before the correction is computed.", "smoothing");
    setupChoice (phase, "PHASE", "Minimum: lowest latency (256 samples). Linear: no phase change, latency N/2 + 256 (2304 samples at 48 kHz).", "phase");
    enabled.setTooltip ("Turns the correction on or off (the latency stays).");
    enabledAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.state, "enabled", enabled);
    content.addAndMakeVisible (enabled);
    safeGain.setTooltip ("Lowers the whole curve by its largest boost, so the correction never adds level (no clipping).");
    safeGainAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.state, "safegain", safeGain);
    content.addAndMakeVisible (safeGain);
    loadButton.setTooltip ("Load a measurement (text: frequency in Hz and level in dB on each line; other lines are skipped).");
    loadButton.onClick = [this] { loadFile(); };
    clearButton.onClick = [this] { proc.clearMeasurement(); status = "Measurement cleared"; };
    for (auto* b : { &loadButton, &clearButton })
    {
        b->setColour (TextButton::buttonColourId, xazaui::panel);
        b->setColour (TextButton::textColourOffId, xazaui::text);
        content.addAndMakeVisible (*b);
    }
    int id = 1;
    for (const auto& fp : MonitorCalibratorProcessor::factoryPresets()) presets.addItem (fp.name, id++);
    presets.setTextWhenNothingSelected ("Factory presets");
    presets.onChange = [this] { proc.applyFactoryPreset (presets.getSelectedId() - 1); };
    content.addAndMakeVisible (presets);
    setResizable (true, true);
    setResizeLimits (designW * 6 / 10, designH * 6 / 10, designW * 2, designH * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) designW / designH);
    setSize (designW, designH);
    curve.update();
    startTimerHz (30);
}

MonitorCalibratorEditor::~MonitorCalibratorEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void MonitorCalibratorEditor::loadFile()
{
    chooser = std::make_unique<FileChooser> ("Load measurement", File(), "*.txt;*.csv;*.frd;*.dat");
    chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [this] (const FileChooser& fc)
    {
        const auto f = fc.getResult();
        if (! f.existsAsFile()) return;
        if (f.getSize() > 4 * 1024 * 1024) { status = "File too large (over 4 MB)"; return; }
        const int n = proc.loadMeasurementText (f.loadFileAsString(), f.getFileName());
        status = n > 1 ? String (n) + " points read from " + f.getFileName() : "No \"frequency dB\" lines found in " + f.getFileName();
    });
}

void MonitorCalibratorEditor::setupKnob (Knob& k, const char* name, const char* tip, const String& paramId, Colour c)
{
    k.slider.setTextBoxStyle (Slider::TextBoxBelow, false, 80, 18);
    k.slider.setTooltip (tip);
    k.slider.setColour (Slider::rotarySliderFillColourId, c);
    k.label.setText (name, dontSendNotification);
    k.label.setJustificationType (Justification::centred);
    k.label.setFont (FontOptions (11.0f, Font::bold));
    k.attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.state, paramId, k.slider);
    content.addAndMakeVisible (k.slider);
    content.addAndMakeVisible (k.label);
}

void MonitorCalibratorEditor::setupChoice (Choice& c, const char* name, const char* tip, const String& paramId)
{
    if (auto* p = dynamic_cast<AudioParameterChoice*> (proc.state.getParameter (paramId))) c.box.addItemList (p->choices, 1);
    c.box.setTooltip (tip);
    c.attachment = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (proc.state, paramId, c.box);
    c.label.setText (name, dontSendNotification);
    c.label.setJustificationType (Justification::centred);
    c.label.setFont (FontOptions (11.0f, Font::bold));
    content.addAndMakeVisible (c.box);
    content.addAndMakeVisible (c.label);
}

void MonitorCalibratorEditor::resized()
{
    content.setBounds (0, 0, designW, designH);
    content.setTransform (AffineTransform::scale ((float) getWidth() / designW, (float) getHeight() / designH));
    auto header = Rectangle<int> (0, 0, designW, 56).reduced (16, 12);
    presets.setBounds (header.removeFromRight (200));
    header.removeFromRight (12);
    clearButton.setBounds (header.removeFromRight (80));
    header.removeFromRight (8);
    loadButton.setBounds (header.removeFromRight (170));
    auto body = Rectangle<int> (0, 56, designW, designH - 56).reduced (16, 10);
    sideArea = body.removeFromRight (200);
    body.removeFromRight (12);
    auto strip = body.removeFromBottom (150);
    body.removeFromBottom (8);
    curve.setBounds (body);
    shapeArea = strip.removeFromLeft ((strip.getWidth() - 10) * 55 / 100); strip.removeFromLeft (10);
    rangeArea = strip;
    auto place = [] (Knob& k, Rectangle<int> r) { r = r.reduced (3, 0); k.label.setBounds (r.removeFromTop (14)); k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, juce::jmin (80, r.getWidth()), 18); k.slider.setBounds (r); };
    {
        auto a = shapeArea.reduced (6, 6); a.removeFromTop (18);
        const int w = a.getWidth() / 4;
        place (amount, a.removeFromLeft (w)); place (maxBoost, a.removeFromLeft (w)); place (maxCut, a.removeFromLeft (w)); place (tilt, a);
        auto b = rangeArea.reduced (6, 6); b.removeFromTop (18);
        const int wb = b.getWidth() / 3;
        place (low, b.removeFromLeft (wb)); place (high, b.removeFromLeft (wb));
        auto cc = b.reduced (8, 0);
        smoothing.label.setBounds (cc.removeFromTop (14)); smoothing.box.setBounds (cc.removeFromTop (26)); cc.removeFromTop (8);
        phase.label.setBounds (cc.removeFromTop (14)); phase.box.setBounds (cc.removeFromTop (26));
    }
    auto s = sideArea.reduced (10, 8);
    s.removeFromTop (22);
    enabled.setBounds (s.removeFromTop (30)); s.removeFromTop (6);
    safeGain.setBounds (s.removeFromTop (30));
}

void MonitorCalibratorEditor::timerCallback()
{
    auto& m = proc.meters();
    auto fall = [] (float current, float v) { return v >= current ? v : jmax (v, current - 1.5f); };
    inPeak = fall (inPeak, m.inPeakDb.load());
    outPk = fall (outPk, m.outPeakDb.load());
    curve.update();
    repaint (sideArea);
    repaint (0, 0, designW, 56);
}

void MonitorCalibratorEditor::paint (Graphics& g)
{
    using namespace xazaui;
    g.fillAll (background);
    g.addTransform (content.getTransform());
    g.setColour (text); g.setFont (FontOptions (19.0f, Font::bold));
    g.drawText ("XAZA MONITOR CALIBRATOR", 16, 8, 340, 24, Justification::centredLeft);
    g.setColour (green); g.setFont (FontOptions (10.0f));
    g.drawText ("XAZAINSPAIN AUDIO TECHNOLOGIES", 16, 30, 300, 14, Justification::centredLeft);
    const auto name = proc.measurementName();
    g.setColour (name.isEmpty() ? dim : text); g.setFont (FontOptions (12.0f));
    g.drawText (status.isNotEmpty() ? status : (name.isEmpty() ? String ("No measurement") : "Measurement: " + name), 360, 18, 360, 20, Justification::centredLeft);
    g.setColour (panelEdge); g.drawHorizontalLine (56, 0.0f, (float) designW);
    const std::pair<Rectangle<int>, const char*> groups[] = { { shapeArea, "CORRECTION" }, { rangeArea, "RANGE / FILTER" }, { sideArea, "STATUS" } };
    const Colour gc[] = { green, resultColour, panelEdge };
    int i = 0;
    for (const auto& [a, gname] : groups)
    {
        g.setColour (panel); g.fillRoundedRectangle (a.toFloat(), 4.0f);
        g.setColour (gc[i].withAlpha (0.6f)); g.drawRoundedRectangle (a.toFloat(), 4.0f, 1.0f);
        g.setColour (i < 2 ? gc[i] : dim); g.setFont (FontOptions (11.0f, Font::bold));
        g.drawText (gname, a.reduced (10, 6).removeFromTop (14), Justification::centredLeft);
        ++i;
    }
    auto s = sideArea.reduced (10, 8);
    s.setY (safeGain.getBottom() + 14);
    auto line = [&] (const String& label, const String& value, Colour c)
    {
        auto r = s.removeFromTop (32);
        g.setColour (dim); g.setFont (FontOptions (10.0f, Font::bold)); g.drawText (label, r.removeFromTop (13), Justification::centredLeft);
        g.setColour (c); g.setFont (FontOptions (14.0f, Font::bold)); g.drawText (value, r, Justification::centredLeft);
    };
    auto& m = proc.meters();
    line ("POINTS", String ((int) proc.measurementCopy().size()), text);
    line ("CORRECTION RANGE", String (m.minCorrDb.load(), 1) + " .. " + String (m.maxCorrDb.load(), 1) + " dB", text);
    line ("IN PEAK", inPeak <= -119.0f ? String ("-inf") : String (inPeak, 1) + " dBFS", text);
    line ("OUT PEAK", outPk <= -119.0f ? String ("-inf") : String (outPk, 1) + " dBFS", outPk > -0.1f ? red : text);
    line ("LATENCY", String (proc.latencySamples()) + " smp", text);
}
