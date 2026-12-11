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
