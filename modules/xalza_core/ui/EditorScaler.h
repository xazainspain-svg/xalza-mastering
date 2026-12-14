#pragma once

namespace xalza
{
/** Uniform resizing for the fixed-layout XAZA editors.
    The editor keeps laying itself out at its design size; every child gets the same scale
    transform and paint() draws through it, so text, knobs and panels stay sharp vector graphics
    at any size. The window keeps its proportions between 60 % and 200 % of the design size,
    can be dragged by its corner (or by the host's own frame), and the scale is stored in the
    plugin state, so a session reopens at the size it was left at. */
class EditorScaler
{
public:
    static constexpr float minScale = 0.6f, maxScale = 2.0f;

    /** Call from the constructor instead of setSize(). state: a tree saved with the plugin state. */
    void init (juce::AudioProcessorEditor& editor, int designWidth, int designHeight, juce::ValueTree state)
    {
        baseW = designWidth;
        baseH = designHeight;
        store = state;
        const auto saved = store.isValid() ? (float) (double) store.getProperty (propertyId, 1.0) : 1.0f;
        scale = juce::jlimit (minScale, maxScale, saved);
        ready = false;   // the limits below resize the empty editor: not a user resize
        editor.setResizable (true, true);
        editor.setResizeLimits (juce::roundToInt (baseW * minScale), juce::roundToInt (baseH * minScale),
                                juce::roundToInt (baseW * maxScale), juce::roundToInt (baseH * maxScale));
        if (auto* c = editor.getConstrainer())
            c->setFixedAspectRatio ((double) baseW / (double) baseH);
        ready = true;
        editor.setSize (juce::roundToInt (baseW * scale), juce::roundToInt (baseH * scale));
    }

    /** Design-size change (e.g. a panel row added): keeps the current scale. */
    void setDesignSize (juce::AudioProcessorEditor& editor, int designWidth, int designHeight)
    {
        if (designWidth == baseW && designHeight == baseH) return;
        baseW = designWidth;
        baseH = designHeight;
        editor.setResizeLimits (juce::roundToInt (baseW * minScale), juce::roundToInt (baseH * minScale),
                                juce::roundToInt (baseW * maxScale), juce::roundToInt (baseH * maxScale));
        if (auto* c = editor.getConstrainer())
            c->setFixedAspectRatio ((double) baseW / (double) baseH);
        editor.setSize (juce::roundToInt (baseW * scale), juce::roundToInt (baseH * scale));
    }

    /** First thing in resized(): reads the new scale and returns the design-size area to lay out. */
    juce::Rectangle<int> begin (const juce::AudioProcessorEditor& editor)
    {
        if (ready && baseW > 0 && editor.getWidth() > 0)
            scale = juce::jlimit (minScale * 0.9f, maxScale * 1.1f, (float) editor.getWidth() / (float) baseW);
        if (ready && store.isValid() && std::abs ((float) (double) store.getProperty (propertyId, 1.0) - scale) > 1.0e-3f)
            store.setProperty (propertyId, scale, nullptr);
        return bounds();
    }

    /** Last thing in resized(): applies the scale to every child except the resize corner. */
    void end (juce::AudioProcessorEditor& editor) const
    {
        const auto t = juce::AffineTransform::scale (scale);
        for (auto* c : editor.getChildren())
            if (! isResizer (c))
                c->setTransform (t);
    }

    /** First thing in paint(): draw at design size from here on. */
    void apply (juce::Graphics& g) const   { g.addTransform (juce::AffineTransform::scale (scale)); }

    juce::Rectangle<int> bounds() const noexcept { return { 0, 0, baseW, baseH }; }
    /** A design-size area in window pixels (for repaint() of a region). */
    juce::Rectangle<int> toWindow (juce::Rectangle<int> r) const
    {
        return r.toFloat().transformedBy (juce::AffineTransform::scale (scale)).getSmallestIntegerContainer().expanded (1);
    }
    float getScale() const noexcept { return scale; }

    static bool isResizer (const juce::Component* c) noexcept
    {
        return dynamic_cast<const juce::ResizableCornerComponent*> (c) != nullptr
            || dynamic_cast<const juce::ResizableBorderComponent*> (c) != nullptr;
    }

private:
    static inline const juce::Identifier propertyId { "uiScale" };
    int baseW = 0, baseH = 0;
    float scale = 1.0f;
    bool ready = false;
    juce::ValueTree store;
};
} // namespace xalza
