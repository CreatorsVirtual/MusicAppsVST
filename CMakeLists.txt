cmake_minimum_required(VERSION 3.22)
project(MusicAppsVST VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set_property(GLOBAL PROPERTY USE_FOLDERS ON)

# ----------------------------------------------------------------------------
# JUCE 8 (WebView2 support). Local checkout optional:  -DMA_JUCE_PATH=C:/SDKs/JUCE
# Windows also needs the WebView2 NuGet package: -DJUCE_WEBVIEW2_PACKAGE_LOCATION=<folder>
# (the GitHub workflow and build.bat download it automatically).
# ----------------------------------------------------------------------------
set(MA_JUCE_PATH "" CACHE PATH "Path to an existing JUCE 8 checkout (optional)")
set(MA_JUCE_TAG "8.0.9" CACHE STRING "JUCE tag to fetch when no local path is given")
option(MA_COPY_TO_SYSTEM "Copy built plugins to the system VST3 folder (needs admin, non-fatal)" OFF)

if(MA_JUCE_PATH AND EXISTS "${MA_JUCE_PATH}/CMakeLists.txt")
    message(WARNING "Local JUCE: make sure cmake/juce-webview2-no-recursion.patch is applied to it (Windows crash fix).")
    add_subdirectory("${MA_JUCE_PATH}" "${CMAKE_BINARY_DIR}/JUCE" EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG        ${MA_JUCE_TAG}
        GIT_SHALLOW    TRUE
        # Fix for a WebView2 creation-failure recursion that crashed Studio One (stack overflow).
        PATCH_COMMAND  ${CMAKE_COMMAND} -DPATCH=${CMAKE_CURRENT_SOURCE_DIR}/cmake/juce-webview2-no-recursion.patch
                       -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/ApplyJucePatch.cmake
        UPDATE_DISCONNECTED TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

# ----------------------------------------------------------------------------
# ma_add_web_app(<target> ...)  one VST3 instrument hosting one unchanged HTML app
# ----------------------------------------------------------------------------
function(ma_add_web_app target)
    cmake_parse_arguments(A "" "NAME;CODE;APP_ID;HTML;LS_PREFIXES;HOST_CLOCK;HARDWARE_MIDI;WIDTH;HEIGHT" "" ${ARGN})

    juce_add_plugin(${target}
        PRODUCT_NAME                "${A_NAME}"
        COMPANY_NAME                "Creators Virtual"
        BUNDLE_ID                   "com.creatorsvirtual.${A_APP_ID}"
        PLUGIN_MANUFACTURER_CODE    Crvl
        PLUGIN_CODE                 ${A_CODE}
        FORMATS                     VST3
        IS_SYNTH                    TRUE
        NEEDS_MIDI_INPUT            TRUE
        NEEDS_MIDI_OUTPUT           TRUE
        IS_MIDI_EFFECT              FALSE
        EDITOR_WANTS_KEYBOARD_FOCUS TRUE
        VST3_CATEGORIES             Instrument Generator
        NEEDS_WEB_BROWSER           TRUE
        NEEDS_WEBVIEW2              TRUE
        COPY_PLUGIN_AFTER_BUILD     FALSE)

    juce_add_binary_data(${target}_Bin
        HEADER_NAME AppBinary.h
        NAMESPACE   AppBinary
        SOURCES     "${CMAKE_CURRENT_SOURCE_DIR}/apps/${A_HTML}"
                    "${CMAKE_CURRENT_SOURCE_DIR}/Source/bridge.js"
                    "${CMAKE_CURRENT_SOURCE_DIR}/Source/skins.json")

    target_sources(${target} PRIVATE
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp
        Source/HostWindow.cpp
        Source/Renders.cpp
        Source/Skins.cpp)
    if(WIN32)
        target_sources(${target} PRIVATE Source/Win32Dock.cpp)
    endif()

    target_include_directories(${target} PRIVATE Source)

    target_compile_definitions(${target} PUBLIC
        JUCE_WEB_BROWSER=1
        JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING=1
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_DISPLAY_SPLASH_SCREEN=0
        MA_APP_ID="${A_APP_ID}"
        MA_HTML_FILE="${A_HTML}"
        MA_LS_PREFIXES="${A_LS_PREFIXES}"
        MA_DEFAULT_HOST_CLOCK=${A_HOST_CLOCK}
        MA_DEFAULT_HARDWARE_MIDI=${A_HARDWARE_MIDI}
        MA_DEFAULT_WIDTH=${A_WIDTH}
        MA_DEFAULT_HEIGHT=${A_HEIGHT})

    target_link_libraries(${target}
        PRIVATE
            ${target}_Bin
            juce::juce_audio_utils
            juce::juce_gui_extra
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_lto_flags
            juce::juce_recommended_warning_flags)

    if(MSVC)
        target_compile_options(${target} PRIVATE /MP)
        # Static CRT: no Visual C++ redistributable needed on the second PC.
        set_property(TARGET ${target} ${target}_VST3 ${target}_Bin PROPERTY
            MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endif()

    # Put the HTML inside the bundle too (Contents/Resources/app). The plugin prefers this copy,
    # so an updated app can be dropped in without rebuilding. The compiled-in copy is the fallback.
    get_target_property(_artefact ${target}_VST3 JUCE_PLUGIN_ARTEFACT_FILE)
    add_custom_command(TARGET ${target}_VST3 POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "${_artefact}/Contents/Resources/app"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/apps/${A_HTML}" "${_artefact}/Contents/Resources/app/${A_HTML}"
        VERBATIM)

    if(MA_COPY_TO_SYSTEM AND WIN32)
        file(TO_CMAKE_PATH "$ENV{CommonProgramFiles}/VST3" _dest)
        add_custom_command(TARGET ${target}_VST3 POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_directory "${_artefact}" "${_dest}/${A_NAME}.vst3"
            VERBATIM)
    endif()
endfunction()

# ----------------------------------------------------------------------------
# The apps (HTML copied byte-for-byte from D:\MusicApps on 2026-12-14)
# ----------------------------------------------------------------------------
ma_add_web_app(ChopShopXT
    NAME "ChopShop XT"           CODE ChSx  APP_ID chopshop-xt   HTML ChopShop-XT.html
    LS_PREFIXES "chopshopxt."    HOST_CLOCK 0  HARDWARE_MIDI 0   WIDTH 1280 HEIGHT 860)

ma_add_web_app(ChordLabXT
    NAME "ChordLab XT"           CODE ClXt  APP_ID chordlab-xt   HTML ChordLab-XT.html
    LS_PREFIXES "chordlabxt."    HOST_CLOCK 1  HARDWARE_MIDI 0   WIDTH 1240 HEIGHT 820)

ma_add_web_app(Strata16
    NAME "STRATA-16"             CODE St16  APP_ID strata-16     HTML STRATA16-Offline.html
    LS_PREFIXES "strata16"       HOST_CLOCK 1  HARDWARE_MIDI 0   WIDTH 1360 HEIGHT 900)

ma_add_web_app(MpcCompanion
    NAME "MPC Sample Companion"  CODE MpcC  APP_ID mpc-companion HTML MPC-Sample-Companion.html
    LS_PREFIXES "mpcs."          HOST_CLOCK 0  HARDWARE_MIDI 1   WIDTH 1240 HEIGHT 860)

ma_add_web_app(CrateLab
    NAME "Crate Lab"             CODE CrLb  APP_ID crate-lab     HTML CrateLab.html
    LS_PREFIXES "cratelab."      HOST_CLOCK 0  HARDWARE_MIDI 0   WIDTH 1400 HEIGHT 900)

# ----------------------------------------------------------------------------
# Headless processor test (timing, clock, state):  -DMA_BUILD_TESTS=ON
# ----------------------------------------------------------------------------
option(MA_BUILD_TESTS "Build the headless processor test" OFF)
if(MA_BUILD_TESTS)
    # Links the STRATA-16 shared-code library directly (same compiled processor as the plugin).
    add_executable(MaProcessorTest tests/ProcessorTest.cpp)
    target_include_directories(MaProcessorTest PRIVATE Source $<TARGET_PROPERTY:Strata16,INCLUDE_DIRECTORIES>)
    target_compile_definitions(MaProcessorTest PRIVATE $<TARGET_PROPERTY:Strata16,COMPILE_DEFINITIONS>)
    target_link_libraries(MaProcessorTest PRIVATE Strata16)
endif()
