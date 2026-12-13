# XAZA TUNE: real-time vocal pitch correction (own folder; uses xalza_core read-only)
juce_add_plugin(XazaTune
    COMPANY_NAME "XAZA"
    BUNDLE_ID com.xaza.Tune
    PLUGIN_MANUFACTURER_CODE Xalz
    PLUGIN_CODE XTun
    FORMATS ${XALZA_FORMATS}
    PRODUCT_NAME "XAZA TUNE"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    VST3_CATEGORIES Fx Pitch Shift
    AU_MAIN_TYPE kAudioUnitType_MusicEffect)
target_sources(XazaTune PRIVATE Plugin.cpp)
xalza_configure_plugin(XazaTune)

if(XALZA_BUILD_TESTS)
    juce_add_console_app(XazaTuneTests PRODUCT_NAME "XazaTuneTests")
    target_sources(XazaTuneTests PRIVATE tests/TuneTests.cpp)
    juce_generate_juce_header(XazaTuneTests)
    target_compile_definitions(XazaTuneTests PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(XazaTuneTests PRIVATE XazaTune xalza_core juce::juce_opengl juce::juce_audio_utils juce::juce_dsp
        PUBLIC juce::juce_recommended_config_flags)
endif()

if(XALZA_BUILD_TESTS)
    # Offline render of the real editor (compiles the plugin source directly)
    juce_add_console_app(XazaTuneSnapshot PRODUCT_NAME "XazaTuneSnapshot")
    target_sources(XazaTuneSnapshot PRIVATE tests/TuneSnapshot.cpp)
    juce_generate_juce_header(XazaTuneSnapshot)
    target_compile_definitions(XazaTuneSnapshot PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(XazaTuneSnapshot PRIVATE xalza_core juce::juce_opengl juce::juce_audio_utils juce::juce_dsp
        PUBLIC juce::juce_recommended_config_flags)
endif()
