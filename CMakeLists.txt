cmake_minimum_required(VERSION 3.22)
project(XalzaMastering VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set_property(GLOBAL PROPERTY USE_FOLDERS ON)

option(XALZA_BUILD_TESTS "Build DSP unit tests" ON)
set(XALZA_JUCE_PATH "" CACHE PATH "Local JUCE checkout (empty = download)")

if(XALZA_JUCE_PATH)
    add_subdirectory(${XALZA_JUCE_PATH} JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 9.0.7
        GIT_SHALLOW ON)
    FetchContent_MakeAvailable(JUCE)
endif()

juce_add_module(${CMAKE_CURRENT_SOURCE_DIR}/modules/xalza_core)

set(XALZA_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND XALZA_FORMATS AU)
endif()

# Optional design assets (see assets/README.md). Any missing file falls back to the procedural look.
set(XALZA_KNOB_FRAMES 128 CACHE STRING "Number of frames in assets/knob_filmstrip.png")
set(XALZA_ASSET_FILES "")
set(XALZA_ASSET_DEFS "")
foreach(asset knob_filmstrip knob_base knob_pointer panel_background)
    if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/assets/${asset}.png)
        list(APPEND XALZA_ASSET_FILES ${CMAKE_CURRENT_SOURCE_DIR}/assets/${asset}.png)
        string(TOUPPER ${asset} ASSET_UPPER)
        list(APPEND XALZA_ASSET_DEFS XALZA_HAS_${ASSET_UPPER}=1)
    endif()
endforeach()
if(XALZA_ASSET_FILES)
    juce_add_binary_data(XalzaAssets SOURCES ${XALZA_ASSET_FILES})
endif()

# Common settings for every plugin in the collection
function(xalza_configure_plugin target)
    juce_generate_juce_header(${target})
    target_compile_definitions(${target} PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_DISPLAY_SPLASH_SCREEN=0)
    if(XALZA_ASSET_FILES)
        target_link_libraries(${target} PRIVATE XalzaAssets)
        target_compile_definitions(${target} PRIVATE XALZA_HAS_ASSETS=1 ${XALZA_ASSET_DEFS}
                                                     XALZA_KNOB_FRAMES=${XALZA_KNOB_FRAMES})
    endif()
    target_link_libraries(${target}
        PRIVATE xalza_core juce::juce_audio_utils juce::juce_dsp
        PUBLIC juce::juce_recommended_config_flags
               juce::juce_recommended_lto_flags
               juce::juce_recommended_warning_flags)
endfunction()

add_subdirectory(plugins/Limiter)
add_subdirectory(plugins/Meter)

if(XALZA_BUILD_TESTS)
    add_subdirectory(tests)
endif()
