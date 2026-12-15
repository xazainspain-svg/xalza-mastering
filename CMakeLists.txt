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
        PRIVATE xalza_core juce::juce_opengl juce::juce_audio_utils juce::juce_dsp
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
    # optional 5th argument MIX: mixing collection (no "Mastering" VST3 category)
    set(collection Mastering)
    if(ARGC GREATER 4 AND "${ARGV4}" STREQUAL "MIX")
        set(collection "")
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
        VST3_CATEGORIES Fx ${category} ${collection}
        AU_MAIN_TYPE kAudioUnitType_Effect)
    target_sources(${target} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/plugins/${folder}/Plugin.cpp)
    xalza_configure_plugin(${target})
    if(collection STREQUAL "")
        target_compile_definitions(${target} PUBLIC XAZA_THEME_MIX=1)   # dark console finish, amber light
    endif()
endfunction()

xaza_add_plugin(Eq        XEqu "XAZA EQ8"        EQ)
xaza_add_plugin(Comp      XCmp "XAZA C1"      Dynamics)
xaza_add_plugin(Clip      XClp "XAZA CL1"      Distortion)
xaza_add_plugin(Sat       XSat "XAZA HS1"       Distortion)
xaza_add_plugin(Stereo    XStr "XAZA SI3"    Spatial)
xaza_add_plugin(Multiband XMbd "XAZA MB4" Dynamics)
xaza_add_plugin(DynEq     XDeq "XAZA DQ3"     EQ)
xaza_add_plugin(DeEss     XDes "XAZA DS1"    Dynamics)
xaza_add_plugin(Transient XTrn "XAZA TS1" Dynamics)
xaza_add_plugin(Master    XMst "XAZA MC1"    Mastering)
xaza_add_plugin(Spectra   XSpc "XAZA RS1"   EQ)
xaza_add_plugin(Expand    XExp "XAZA UX1"    Dynamics)
xaza_add_plugin(Impact    XImp "XAZA PX1"    Dynamics)
xaza_add_plugin(Micro     XMic "XAZA MD1"     Dynamics)
xaza_add_plugin(StereoFix XSfx "XAZA SC1" Spatial)
xaza_add_plugin(Reference XRef "XAZA RM1" Analyzer)
xaza_add_plugin(Maximizer XMax "XAZA LX1" Dynamics)

# XAZA MIX: mixing collection (per track / bus), same core and editor
xaza_add_plugin(Strip     XStp "XAZA CS1" Dynamics MIX)
xaza_add_plugin(Gate      XGat "XAZA GT1" Dynamics MIX)
xaza_add_plugin(Duck      XDuk "XAZA SD1" Dynamics MIX)
xaza_add_plugin(Delay     XDly "XAZA DL1" Delay MIX)
xaza_add_plugin(Reverb    XRvb "XAZA RV1" Reverb MIX)
xaza_add_plugin(Fet       XFet "XAZA FC1" Dynamics MIX)
xaza_add_plugin(Opto      XOpt "XAZA OC1" Dynamics MIX)
xaza_add_plugin(Bus       XBus "XAZA BC1" Dynamics MIX)
xaza_add_plugin(VariMu    XVmu "XAZA VC1" Dynamics MIX)
xaza_add_plugin(ConsoleEq XCeq "XAZA CQ1" EQ MIX)
xaza_add_plugin(PassiveEq XPeq "XAZA PQ1" EQ MIX)
xaza_add_plugin(Mod       XMod "XAZA MO1" Modulation MIX)
xaza_add_plugin(Sibilance XSib "XAZA VD1" Dynamics MIX)

# XAZA TUNE (own folder, own CMakeLists: needs MIDI input)
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/plugins/Tune/CMakeLists.txt)
    add_subdirectory(plugins/Tune)
endif()

if(XALZA_BUILD_TESTS)
    add_subdirectory(tests)
endif()

# CI aggregate: only the shipped plugin formats (no Standalone) and the conformance tests
add_custom_target(xaza_ci)
foreach(t XazaEq XazaComp XazaClip XazaSat XazaStereo XazaMultiband XazaDynEq XazaDeEss XazaTransient
          XazaMaster XazaSpectra XazaExpand XazaImpact XazaMicro XazaStereoFix XazaReference XazaMaximizer
          XalzaLimiter XalzaMeter XazaTune XazaStrip XazaGate XazaDuck XazaDelay XazaReverb
          XazaFet XazaOpto XazaBus XazaVariMu XazaConsoleEq XazaPassiveEq XazaMod XazaSibilance)
    foreach(f VST3 AU)
        if(TARGET ${t}_${f})
            add_dependencies(xaza_ci ${t}_${f})
        endif()
    endforeach()
endforeach()
foreach(t XalzaCoreTests XalzaMeterConformance)
    if(TARGET ${t})
        add_dependencies(xaza_ci ${t})
    endif()
endforeach()
