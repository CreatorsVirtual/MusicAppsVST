cmake_minimum_required(VERSION 3.22)

project(ToneVocal VERSION 1.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set_property(GLOBAL PROPERTY USE_FOLDERS ON)

# ----------------------------------------------------------------------------
# JUCE: use a local checkout if provided, otherwise fetch a pinned stable tag.
#   cmake -B build -DTONEVOCAL_JUCE_PATH=C:/SDKs/JUCE
# ----------------------------------------------------------------------------
set(TONEVOCAL_JUCE_PATH "" CACHE PATH "Path to an existing JUCE checkout (optional)")
set(TONEVOCAL_JUCE_TAG "8.0.4" CACHE STRING "JUCE git tag to fetch when no local path is given")
option(TONEVOCAL_VST3_MANIFEST "Generate moduleinfo.json after build (disable when cross-compiling)" ON)
option(TONEVOCAL_COPY_TO_SYSTEM "Copy the .vst3 to the system VST3 folder after build (non-fatal if denied)" ON)

if(TONEVOCAL_JUCE_PATH AND EXISTS "${TONEVOCAL_JUCE_PATH}/CMakeLists.txt")
    message(STATUS "ToneVocal: using local JUCE at ${TONEVOCAL_JUCE_PATH}")
    add_subdirectory("${TONEVOCAL_JUCE_PATH}" "${CMAKE_BINARY_DIR}/JUCE" EXCLUDE_FROM_ALL)
else()
    message(STATUS "ToneVocal: fetching JUCE ${TONEVOCAL_JUCE_TAG}")
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG        ${TONEVOCAL_JUCE_TAG}
        GIT_SHALLOW    TRUE
        GIT_PROGRESS   TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

# ----------------------------------------------------------------------------
# Plugin target (VST3 only, 64-bit)
# ----------------------------------------------------------------------------
juce_add_plugin(ToneVocal
    PRODUCT_NAME                "ToneVocal"
    COMPANY_NAME                "Creators Virtual"
    BUNDLE_ID                   "com.creatorsvirtual.tonevocal"
    PLUGIN_MANUFACTURER_CODE    Crvl
    PLUGIN_CODE                 TnVc
    FORMATS                     VST3
    IS_SYNTH                    FALSE
    NEEDS_MIDI_INPUT            FALSE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    VST3_CATEGORIES             Fx "Pitch Shift"
    COPY_PLUGIN_AFTER_BUILD     FALSE
    VST3_AUTO_MANIFEST          ${TONEVOCAL_VST3_MANIFEST})

target_sources(ToneVocal PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/DSP/PitchDetector.cpp
    Source/DSP/PitchShifter.cpp
    Source/DSP/ScaleQuantizer.cpp
    Source/DSP/VocalEnhancer.cpp)

# Shared MusicApps skins (global skin setting in %LOCALAPPDATA%\MusicAppsVST\settings.json)
set(TONEVOCAL_SHARED_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../Source" CACHE PATH "MusicAppsVST Source folder (Skins.cpp, skins.json)")
juce_add_binary_data(ToneVocalSkins HEADER_NAME ToneVocalSkins.h NAMESPACE ToneVocalSkins
    SOURCES "${TONEVOCAL_SHARED_DIR}/skins.json")
target_sources(ToneVocal PRIVATE "${TONEVOCAL_SHARED_DIR}/Skins.cpp")
target_link_libraries(ToneVocal PRIVATE ToneVocalSkins)

target_include_directories(ToneVocal PRIVATE Source "${TONEVOCAL_SHARED_DIR}")

target_compile_definitions(ToneVocal PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(ToneVocal
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

if(MSVC)
    target_compile_options(ToneVocal PRIVATE /MP)
    # Static CRT: no Visual C++ redistributable needed on the second PC (like the original MinGW build).
    set_property(TARGET ToneVocal ToneVocal_VST3 ToneVocalSkins PROPERTY
        MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

# ----------------------------------------------------------------------------
# Post-build: copy bundle into the system VST3 folder. Failure only warns,
# so a non-admin shell still produces a usable build.
# ----------------------------------------------------------------------------
if(TONEVOCAL_COPY_TO_SYSTEM)
    if(WIN32)
        set(_vst3_dest "$ENV{CommonProgramFiles}/VST3")
    elseif(APPLE)
        set(_vst3_dest "$ENV{HOME}/Library/Audio/Plug-Ins/VST3")
    else()
        set(_vst3_dest "$ENV{HOME}/.vst3")
    endif()
    file(TO_CMAKE_PATH "${_vst3_dest}" _vst3_dest)

    get_target_property(_artefact ToneVocal_VST3 JUCE_PLUGIN_ARTEFACT_FILE)
    add_custom_command(TARGET ToneVocal_VST3 POST_BUILD
        COMMAND ${CMAKE_COMMAND}
            "-DSRC=${_artefact}"
            "-DDST=${_vst3_dest}/ToneVocal.vst3"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/CopyVST3.cmake"
        VERBATIM)
endif()

# ----------------------------------------------------------------------------
# Offline DSP test (optional): cmake -DTONEVOCAL_BUILD_TESTS=ON
# ----------------------------------------------------------------------------
option(TONEVOCAL_BUILD_TESTS "Build the offline DSP test executable" OFF)
if(TONEVOCAL_BUILD_TESTS)
    juce_add_console_app(ToneVocalTest PRODUCT_NAME "ToneVocalTest")
    target_sources(ToneVocalTest PRIVATE tests/OfflineTest.cpp)
    target_include_directories(ToneVocalTest PRIVATE Source)
    target_link_libraries(ToneVocalTest PRIVATE ToneVocal juce::juce_audio_utils juce::juce_dsp juce::juce_recommended_config_flags)
    target_compile_definitions(ToneVocalTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
endif()
