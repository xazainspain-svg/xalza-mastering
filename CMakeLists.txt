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

# Licensing (modules/xalza_core/licensing). Release builds must pass the production public key.
set(XAZA_LICENSE_PUBKEY "" CACHE STRING "Ed25519 public key (64 hex chars) for licence keys; empty = development key")
option(XAZA_LICENSE_GATE "After the trial, mute short gaps until a licence is activated" ON)
set(XAZA_STORE_URL "https://xaza.audio" CACHE STRING "Shop page opened by the Buy button")
target_compile_definitions(xalza_core INTERFACE
    XAZA_LICENSE_GATE=$<BOOL:${XAZA_LICENSE_GATE}>
    XAZA_STORE_URL="${XAZA_STORE_URL}")
if(XAZA_LICENSE_PUBKEY)
    if(NOT XAZA_LICENSE_PUBKEY MATCHES "^[0-9a-fA-F]+$")
        message(FATAL_ERROR "XAZA_LICENSE_PUBKEY must be 64 hex characters")
    endif()
    string(LENGTH "${XAZA_LICENSE_PUBKEY}" _pklen)
    if(NOT _pklen EQUAL 64)
        message(FATAL_ERROR "XAZA_LICENSE_PUBKEY must be 64 hex characters")
    endif()
    target_compile_definitions(xalza_core INTERFACE XAZA_LICENSE_PUBKEY_HEX="${XAZA_LICENSE_PUBKEY}")
else()
    message(STATUS "XAZA: using the DEVELOPMENT licence key (not for release)")
endif()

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
option(XAZA_LTO "Link-time optimisation (release builds)" ON)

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
               juce::juce_recommended_warning_flags)
    if(XAZA_LTO)
        target_link_libraries(${target} PUBLIC juce::juce_recommended_lto_flags)
    endif()
endfunction()

add_subdirectory(plugins/Limiter)
add_subdirectory(plugins/Meter)

# Plugins built on xalza::PluginBase: one Plugin.cpp each
function(xaza_add_plugin folder code product category)
    set(target Xaza${folder})
    if(NOT EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/plugins/${folder}/Plugin.cpp)
        return()
    endif()
    juce_add_plugin(${target}
        COMPANY_NAME "XAZA"
        BUNDLE_ID com.xaza.${folder}
        PLUGIN_MANUFACTURER_CODE Xalz
        PLUGIN_CODE ${code}
        FORMATS ${XALZA_FORMATS}
        PRODUCT_NAME "${product}"
        IS_SYNTH FALSE
        NEEDS_MIDI_INPUT FALSE
        NEEDS_MIDI_OUTPUT FALSE
        VST3_CATEGORIES Fx ${category} Mastering
        AU_MAIN_TYPE kAudioUnitType_Effect)
    target_sources(${target} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/plugins/${folder}/Plugin.cpp)
    xalza_configure_plugin(${target})
endfunction()

xaza_add_plugin(Eq        XEqu "XAZA EQ"        EQ)
xaza_add_plugin(Comp      XCmp "XAZA COMP"      Dynamics)
xaza_add_plugin(Clip      XClp "XAZA CLIP"      Distortion)
xaza_add_plugin(Sat       XSat "XAZA SAT"       Distortion)
xaza_add_plugin(Stereo    XStr "XAZA STEREO"    Spatial)
xaza_add_plugin(Multiband XMbd "XAZA MULTIBAND" Dynamics)
xaza_add_plugin(DynEq     XDeq "XAZA DYNEQ"     EQ)
xaza_add_plugin(DeEss     XDes "XAZA DE-ESS"    Dynamics)
xaza_add_plugin(Transient XTrn "XAZA TRANSIENT" Dynamics)
xaza_add_plugin(Master    XMst "XAZA MASTER"    Mastering)
xaza_add_plugin(Spectra   XSpc "XAZA SPECTRA"   EQ)
xaza_add_plugin(Expand    XExp "XAZA EXPAND"    Dynamics)
xaza_add_plugin(Impact    XImp "XAZA IMPACT"    Dynamics)
xaza_add_plugin(Micro     XMic "XAZA MICRO"     Dynamics)
xaza_add_plugin(StereoFix XSfx "XAZA STEREOFIX" Spatial)
xaza_add_plugin(Reference XRef "XAZA REFERENCE" Analyzer)
xaza_add_plugin(Maximizer XMax "XAZA MAXIMIZER" Dynamics)

# XAZA TUNE (own folder, own CMakeLists: needs MIDI input)
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/plugins/Tune/CMakeLists.txt)
    add_subdirectory(plugins/Tune)
endif()

if(XALZA_BUILD_TESTS)
    add_subdirectory(tests)
endif()
