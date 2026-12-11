juce_add_plugin(XalzaMeter
    COMPANY_NAME "Xalza"
    BUNDLE_ID com.xalza.meter
    PLUGIN_MANUFACTURER_CODE Xalz
    PLUGIN_CODE XMet
    FORMATS ${XALZA_FORMATS}
    PRODUCT_NAME "Xalza Meter"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    VST3_CATEGORIES Fx Analyzer Mastering
    AU_MAIN_TYPE kAudioUnitType_Effect)

target_sources(XalzaMeter PRIVATE Source/PluginProcessor.cpp Source/PluginEditor.cpp)
xalza_configure_plugin(XalzaMeter)
