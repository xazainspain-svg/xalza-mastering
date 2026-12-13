#pragma once

namespace xalza
{
/** Optional GPU rendering for the editors.
    macOS / Linux: an OpenGL context composites the whole editor (on by default).
    Windows: JUCE already renders through Direct2D on the GPU, and attaching OpenGL would
    replace it, so it is off by default there.
    The choice is shared by every XAZA plugin (user settings file, key "gpu"). */
class GpuRenderer
{
public:
    static bool defaultEnabled()
    {
       #if JUCE_WINDOWS
        return false;
       #else
        return true;
       #endif
    }

    static bool isEnabled()
    {
        if (auto* s = settings()) return s->getBoolValue ("gpu", defaultEnabled());
        return defaultEnabled();
    }

    static void setEnabled (bool on)
    {
        if (auto* s = settings()) { s->setValue ("gpu", on); s->saveIfNeeded(); }
    }

    ~GpuRenderer() { detach(); }

    /** Attaches if the user setting allows it. Call from the editor's constructor. */
    void attachIfEnabled (juce::Component& c) { if (isEnabled()) attach (c); }

    void attach (juce::Component& c)
    {
        if (context.isAttached()) return;
        context.setComponentPaintingEnabled (true);
        context.setContinuousRepainting (false);
        context.attachTo (c);
    }

    /** Call first in the editor's destructor, before children go away. */
    void detach() { if (context.isAttached()) context.detach(); }
    bool isAttached() const { return context.isAttached(); }

private:
    static juce::PropertiesFile* settings()
    {
        static std::unique_ptr<juce::PropertiesFile> file = []
        {
            juce::PropertiesFile::Options o;
            o.applicationName = "settings";
            o.filenameSuffix = ".xml";
            o.folderName = "XAZA";
            o.osxLibrarySubFolder = "Application Support";
            o.commonToAllUsers = false;
            return std::make_unique<juce::PropertiesFile> (o);
        }();
        return file.get();
    }

    juce::OpenGLContext context;
};
} // namespace xalza
