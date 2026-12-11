juce_add_plugin(XalzaLimiter
    COMPANY_NAME "Xalza"
    BUNDLE_ID com.xalza.limiter
    PLUGIN_MANUFACTURER_CODE Xalz
    PLUGIN_CODE XLim
    FORMATS ${XALZA_FORMATS}
    PRODUCT_NAME "Xalza Limiter"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    VST3_CATEGORIES Fx Dynamics Mastering
    AU_MAIN_TYPE kAudioUnitType_Effect)

target_sources(XalzaLimiter PRIVATE Source/PluginProcessor.cpp Source/PluginEditor.cpp)
xalza_configure_plugin(XalzaLimiter)
