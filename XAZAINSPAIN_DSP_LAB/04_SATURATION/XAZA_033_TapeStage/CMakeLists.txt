cmake_minimum_required(VERSION 3.22)
project(XazaTapeStage VERSION 1.1.0 LANGUAGES C CXX)

# XAZA TAPE STAGE (catalogue 033). Standalone project: depends only on XazaDSP Core (+ JUCE for the plugin).
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
get_filename_component(XAZA_LAB_ROOT ${CMAKE_CURRENT_SOURCE_DIR}/../.. ABSOLUTE)
if(NOT TARGET xazadsp::core)
    set(XAZADSP_BUILD_TESTS OFF CACHE BOOL "" FORCE)
    add_subdirectory(${XAZA_LAB_ROOT}/00_CORE ${CMAKE_BINARY_DIR}/xazadsp_core)
endif()

add_library(xaza_tps_dsp INTERFACE)
target_include_directories(xaza_tps_dsp INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/DSP)
target_link_libraries(xaza_tps_dsp INTERFACE xazadsp::core)

option(XAZA_TPS_BUILD_TESTS "Engine tests, renderer and benchmark" ON)
option(XAZA_TPS_BUILD_PLUGIN "VST3 / Standalone plugin (needs JUCE)" ON)
set(XAZA_JUCE_PATH "" CACHE PATH "Local JUCE checkout (empty = download 9.0.7)")

if(XAZA_TPS_BUILD_TESTS)
    include(FetchContent)
    FetchContent_Declare(Catch2 GIT_REPOSITORY https://github.com/catchorg/Catch2.git GIT_TAG v3.7.1 GIT_SHALLOW ON)
    FetchContent_MakeAvailable(Catch2)
    add_executable(xaza_tps_tests Tests/EngineTests.cpp)
    target_link_libraries(xaza_tps_tests PRIVATE xaza_tps_dsp Catch2::Catch2WithMain)
    add_executable(tps_render Benchmarks/tps_render.cpp)
    target_link_libraries(tps_render PRIVATE xaza_tps_dsp)
    add_executable(tps_bench Benchmarks/tps_bench.cpp)
    target_link_libraries(tps_bench PRIVATE xaza_tps_dsp)
    include(CTest)
    add_test(NAME xaza_tps_tests COMMAND xaza_tps_tests)
endif()

if(XAZA_TPS_BUILD_PLUGIN)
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
    juce_add_plugin(XazaTapeStage
        COMPANY_NAME "XAZAINSPAIN AUDIO TECHNOLOGIES"
        BUNDLE_ID com.xazainspain.tapestage
        PLUGIN_MANUFACTURER_CODE Xazs
        PLUGIN_CODE XTa1
        PRODUCT_NAME "XAZA Tape Stage"
        VERSION ${PROJECT_VERSION}
        FORMATS ${formats}
        IS_SYNTH FALSE NEEDS_MIDI_INPUT FALSE NEEDS_MIDI_OUTPUT FALSE IS_MIDI_EFFECT FALSE
        EDITOR_WANTS_KEYBOARD_FOCUS FALSE
        COPY_PLUGIN_AFTER_BUILD FALSE
        VST3_CATEGORIES Fx EQ
        AU_MAIN_TYPE kAudioUnitType_Effect)
    target_sources(XazaTapeStage PRIVATE Source/PluginProcessor.cpp GUI/PluginEditor.cpp)
    target_include_directories(XazaTapeStage PRIVATE Source GUI)
    target_compile_definitions(XazaTapeStage PUBLIC
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
    target_link_libraries(XazaTapeStage
        PRIVATE xaza_tps_dsp juce::juce_audio_utils juce::juce_dsp
        PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
    include(${XAZA_LAB_ROOT}/00_CORE/ui/XazaUi.cmake)
    xaza_add_identity(XazaTapeStage TITLE Pacifico-Regular BODY ZillaSlab-Medium BOLD ZillaSlab-Bold)
endif()
