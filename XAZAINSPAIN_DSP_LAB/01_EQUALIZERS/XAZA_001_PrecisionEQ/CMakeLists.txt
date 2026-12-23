cmake_minimum_required(VERSION 3.22)
project(XazaPrecisionEQ VERSION 1.10.0 LANGUAGES C CXX)

# XAZA PRECISION EQ (catalogue 001). Standalone project: depends only on XazaDSP Core (+ JUCE for the plugin).
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
get_filename_component(XAZA_LAB_ROOT ${CMAKE_CURRENT_SOURCE_DIR}/../.. ABSOLUTE)
if(NOT TARGET xazadsp::core)
    set(XAZADSP_BUILD_TESTS OFF CACHE BOOL "" FORCE)
    add_subdirectory(${XAZA_LAB_ROOT}/00_CORE ${CMAKE_BINARY_DIR}/xazadsp_core)
endif()

add_library(xaza_eq_dsp INTERFACE)
target_include_directories(xaza_eq_dsp INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/DSP)
target_link_libraries(xaza_eq_dsp INTERFACE xazadsp::core)

option(XAZA_EQ_BUILD_TESTS "Engine tests, renderer and benchmark" ON)
option(XAZA_EQ_BUILD_PLUGIN "VST3 / Standalone plugin (needs JUCE)" ON)
set(XAZA_JUCE_PATH "" CACHE PATH "Local JUCE checkout (empty = download 9.0.7)")

if(XAZA_EQ_BUILD_TESTS)
    include(FetchContent)
    FetchContent_Declare(Catch2 GIT_REPOSITORY https://github.com/catchorg/Catch2.git GIT_TAG v3.7.1 GIT_SHALLOW ON)
    FetchContent_MakeAvailable(Catch2)
    add_executable(xaza_eq_tests Tests/EngineTests.cpp)
    target_link_libraries(xaza_eq_tests PRIVATE xaza_eq_dsp Catch2::Catch2WithMain)
    add_executable(eq_response Benchmarks/eq_response.cpp)
    target_link_libraries(eq_response PRIVATE xaza_eq_dsp)
    add_executable(eq_bench Benchmarks/eq_bench.cpp)
    target_link_libraries(eq_bench PRIVATE xaza_eq_dsp)
    add_executable(reso_demo Benchmarks/reso_demo.cpp)
    target_link_libraries(reso_demo PRIVATE xaza_eq_dsp)
    include(CTest)
    add_test(NAME xaza_eq_tests COMMAND xaza_eq_tests)
endif()

if(XAZA_EQ_BUILD_PLUGIN)
    if(XAZA_JUCE_PATH)
        add_subdirectory(${XAZA_JUCE_PATH} JUCE)
    else()
        include(FetchContent)
        FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 9.0.7 GIT_SHALLOW ON)
        FetchContent_MakeAvailable(JUCE)
    endif()
    set(formats VST3 Standalone)
    if(APPLE)
        list(APPEND formats AU)
    endif()
    juce_add_plugin(XazaPrecisionEQ
        COMPANY_NAME "XAZAINSPAIN AUDIO TECHNOLOGIES"
        BUNDLE_ID com.xazainspain.precisioneq
        PLUGIN_MANUFACTURER_CODE Xazs
        PLUGIN_CODE XPe1
        PRODUCT_NAME "XAZA Precision EQ"
        VERSION ${PROJECT_VERSION}
        FORMATS ${formats}
        IS_SYNTH FALSE NEEDS_MIDI_INPUT FALSE NEEDS_MIDI_OUTPUT FALSE IS_MIDI_EFFECT FALSE
        EDITOR_WANTS_KEYBOARD_FOCUS FALSE
        COPY_PLUGIN_AFTER_BUILD FALSE
        VST3_CATEGORIES Fx EQ Mastering
        AU_MAIN_TYPE kAudioUnitType_Effect)
    target_sources(XazaPrecisionEQ PRIVATE Source/PluginProcessor.cpp GUI/PluginEditor.cpp)
    target_include_directories(XazaPrecisionEQ PRIVATE Source GUI)
    target_compile_definitions(XazaPrecisionEQ PUBLIC
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
    target_link_libraries(XazaPrecisionEQ
        PRIVATE xaza_eq_dsp juce::juce_audio_utils juce::juce_dsp
        PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
    include(${XAZA_LAB_ROOT}/00_CORE/ui/XazaUi.cmake)
    xaza_add_identity(XazaPrecisionEQ TITLE BarlowSemiCondensed-Bold BODY BarlowSemiCondensed-Medium BOLD BarlowSemiCondensed-Bold)
endif()
