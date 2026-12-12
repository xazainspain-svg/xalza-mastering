juce_add_console_app(XalzaCoreTests PRODUCT_NAME "XalzaCoreTests")
target_sources(XalzaCoreTests PRIVATE CoreTests.cpp)
target_compile_definitions(XalzaCoreTests PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(XalzaCoreTests PRIVATE xalza_core juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

juce_add_console_app(XalzaUiPreview PRODUCT_NAME "XalzaUiPreview")
target_sources(XalzaUiPreview PRIVATE UiPreview.cpp)
target_compile_definitions(XalzaUiPreview PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(XalzaUiPreview PRIVATE xalza_core juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags)

juce_add_console_app(XalzaVisualPreview PRODUCT_NAME "XalzaVisualPreview")
target_sources(XalzaVisualPreview PRIVATE VisualPreview.cpp)
target_compile_definitions(XalzaVisualPreview PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(XalzaVisualPreview PRIVATE xalza_core juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags)

# Offline snapshots of the real editors, with audio running through the real processors
foreach(plugin Limit Scope Eq Comp Clip Sat Stereo Multiband DynEq DeEss Transient Master Spectra)
    if(plugin STREQUAL "Limit")
        set(shared XalzaLimiter)
    elseif(plugin STREQUAL "Scope")
        set(shared XalzaMeter)
    else()
        set(shared Xaza${plugin})
    endif()
    string(TOUPPER ${plugin} PLUGIN_UPPER)
    juce_add_console_app(Xaza${plugin}Snapshot PRODUCT_NAME "Xaza${plugin}Snapshot")
    target_sources(Xaza${plugin}Snapshot PRIVATE EditorSnapshot.cpp)
    juce_generate_juce_header(Xaza${plugin}Snapshot)
    target_compile_definitions(Xaza${plugin}Snapshot PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 XAZA_SNAPSHOT_${PLUGIN_UPPER}=1)
    target_link_libraries(Xaza${plugin}Snapshot PRIVATE ${shared} xalza_core juce::juce_audio_utils juce::juce_dsp
        PUBLIC juce::juce_recommended_config_flags)
endforeach()

# End-to-end test of the SPECTRA reference agent (compiles the plugin source directly)
juce_add_console_app(XazaSpectraAgentTest PRODUCT_NAME "XazaSpectraAgentTest")
target_sources(XazaSpectraAgentTest PRIVATE SpectraAgentTest.cpp)
juce_generate_juce_header(XazaSpectraAgentTest)
target_compile_definitions(XazaSpectraAgentTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 XAZA_NO_PLUGIN_ENTRY=1)
target_link_libraries(XazaSpectraAgentTest PRIVATE xalza_core juce::juce_audio_utils juce::juce_audio_formats juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags)
