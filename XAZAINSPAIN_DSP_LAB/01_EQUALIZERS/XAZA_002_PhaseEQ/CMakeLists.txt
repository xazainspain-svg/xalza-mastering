cmake_minimum_required(VERSION 3.22)
project(XazaPhaseEQ VERSION 1.3.0 LANGUAGES C CXX)

# XAZA PHASE EQ (catalogue 002). Standalone project: depends only on XazaDSP Core (+ JUCE for the plugin).
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
get_filename_component(XAZA_LAB_ROOT ${CMAKE_CURRENT_SOURCE_DIR}/../.. ABSOLUTE)
if(NOT TARGET xazadsp::core)
    set(XAZADSP_BUILD_TESTS OFF CACHE BOOL "" FORCE)
    add_subdirectory(${XAZA_LAB_ROOT}/00_CORE ${CMAKE_BINARY_DIR}/xazadsp_core)
endif()

add_library(xaza_phq_dsp INTERFACE)
target_include_directories(xaza_phq_dsp INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/DSP)
target_link_libraries(xaza_phq_dsp INTERFACE xazadsp::core)
# plain complex products in the FFT / convolution (no per-multiply NaN recovery call), where supported
include(CheckCXXCompilerFlag)
check_cxx_compiler_flag(-fcx-limited-range XAZA_HAS_CX_LIMITED)
if(XAZA_HAS_CX_LIMITED)
    target_compile_options(xaza_phq_dsp INTERFACE -fcx-limited-range)
endif()

option(XAZA_PHQ_BUILD_TESTS "Engine tests, renderer and benchmark" ON)
option(XAZA_PHQ_BUILD_PLUGIN "VST3 / Standalone plugin (needs JUCE)" ON)
set(XAZA_JUCE_PATH "" CACHE PATH "Local JUCE checkout (empty = download 9.0.7)")

if(XAZA_PHQ_BUILD_TESTS)
    include(FetchContent)
    FetchContent_Declare(Catch2 GIT_REPOSITORY https://github.com/catchorg/Catch2.git GIT_TAG v3.7.1 GIT_SHALLOW ON)
    FetchContent_MakeAvailable(Catch2)
    add_executable(xaza_phq_tests Tests/EngineTests.cpp)
    target_link_libraries(xaza_phq_tests PRIVATE xaza_phq_dsp Catch2::Catch2WithMain)
    add_executable(phq_render Benchmarks/phq_render.cpp)
    target_link_libraries(phq_render PRIVATE xaza_phq_dsp)
    add_executable(phq_bench Benchmarks/phq_bench.cpp)
    target_link_libraries(phq_bench PRIVATE xaza_phq_dsp)
    include(CTest)
    add_test(NAME xaza_phq_tests COMMAND xaza_phq_tests)
endif()

if(XAZA_PHQ_BUILD_PLUGIN)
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
    juce_add_plugin(XazaPhaseEQ
        COMPANY_NAME "XAZAINSPAIN AUDIO TECHNOLOGIES"
        BUNDLE_ID com.xazainspain.phaseeq
        PLUGIN_MANUFACTURER_CODE Xazs
        PLUGIN_CODE XPh1
        PRODUCT_NAME "XAZA Phase EQ"
        VERSION ${PROJECT_VERSION}
        FORMATS ${formats}
        IS_SYNTH FALSE NEEDS_MIDI_INPUT FALSE NEEDS_MIDI_OUTPUT FALSE IS_MIDI_EFFECT FALSE
        EDITOR_WANTS_KEYBOARD_FOCUS FALSE
        COPY_PLUGIN_AFTER_BUILD FALSE
        VST3_CATEGORIES Fx EQ
        AU_MAIN_TYPE kAudioUnitType_Effect)
    target_sources(XazaPhaseEQ PRIVATE Source/PluginProcessor.cpp GUI/PluginEditor.cpp)
    target_include_directories(XazaPhaseEQ PRIVATE Source GUI)
    target_compile_definitions(XazaPhaseEQ PUBLIC
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
    target_link_libraries(XazaPhaseEQ
        PRIVATE xaza_phq_dsp juce::juce_audio_utils juce::juce_dsp
        PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
    include(${XAZA_LAB_ROOT}/00_CORE/ui/XazaUi.cmake)
    xaza_add_identity(XazaPhaseEQ TITLE Michroma-Regular BODY BarlowSemiCondensed-Medium BOLD BarlowSemiCondensed-Bold)
endif()
