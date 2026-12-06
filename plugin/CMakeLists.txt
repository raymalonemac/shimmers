cmake_minimum_required(VERSION 3.22)

# Shimmers plugin: the Rings resonator (MIT DSP by Emilie Gillet) as
#   - AUv3 for iOS / iPadOS (AUM, Loopy Pro, GarageBand ...) + standalone app
#   - AU / VST3 / Standalone for macOS
#
# macOS:  cmake -B build -G Xcode && cmake --build build --config Release
# iOS:    cmake -B build-ios -G Xcode -DCMAKE_SYSTEM_NAME=iOS \
#               -DCMAKE_OSX_DEPLOYMENT_TARGET=15.0 -DSHIMMERS_TEAM_ID=YOURTEAMID
#         then open build-ios/Shimmers.xcodeproj, pick your iPhone, Run.

project(Shimmers VERSION 1.0.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)

option(SHIMMERS_MUSIC_EFFECT "Build as a music effect (audio in + MIDI) instead of an instrument" OFF)
set(SHIMMERS_TEAM_ID "" CACHE STRING "Apple development team ID for iOS signing")

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.4
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

if(CMAKE_SYSTEM_NAME STREQUAL "iOS")
    set(SHIMMERS_FORMATS AUv3 Standalone)
elseif(APPLE)
    set(SHIMMERS_FORMATS AU VST3 Standalone)
else()
    set(SHIMMERS_FORMATS VST3 Standalone)
endif()

if(SHIMMERS_MUSIC_EFFECT)
    set(SHIMMERS_IS_SYNTH FALSE)
    set(SHIMMERS_AU_TYPE kAudioUnitType_MusicEffect)
    set(SHIMMERS_VST3_CAT Fx)
else()
    set(SHIMMERS_IS_SYNTH TRUE)
    set(SHIMMERS_AU_TYPE kAudioUnitType_MusicDevice)
    set(SHIMMERS_VST3_CAT Instrument)
endif()

juce_add_plugin(Shimmers
    PRODUCT_NAME "Shimmers"
    COMPANY_NAME "raymalonemac"
    BUNDLE_ID com.raymalonemac.shimmers
    PLUGIN_MANUFACTURER_CODE Rmal
    PLUGIN_CODE Shmr
    FORMATS ${SHIMMERS_FORMATS}
    IS_SYNTH ${SHIMMERS_IS_SYNTH}
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    AU_MAIN_TYPE ${SHIMMERS_AU_TYPE}
    VST3_CATEGORIES ${SHIMMERS_VST3_CAT}
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "Shimmers can use your microphone to excite the resonator."
    IPHONE_SCREEN_ORIENTATIONS UIInterfaceOrientationPortrait
    IPAD_SCREEN_ORIENTATIONS UIInterfaceOrientationPortrait UIInterfaceOrientationLandscapeLeft UIInterfaceOrientationLandscapeRight
    COPY_PLUGIN_AFTER_BUILD FALSE)

juce_add_binary_data(ShimmersData SOURCES Resources/panel.jpg)

set(CORE ${CMAKE_CURRENT_SOURCE_DIR}/../core)
set(CORE_SOURCES
    ${CORE}/shimmers_api.cc
    ${CORE}/shimmers_engine.cc
    ${CORE}/rings/dsp/part.cc
    ${CORE}/rings/dsp/string.cc
    ${CORE}/rings/dsp/resonator.cc
    ${CORE}/rings/dsp/fm_voice.cc
    ${CORE}/rings/dsp/string_synth_part.cc
    ${CORE}/rings/resources.cc
    ${CORE}/stmlib/dsp/units.cc
    ${CORE}/stmlib/utils/random.cc)
# TEST makes stmlib use portable C++ instead of ARM assembly.
# _USE_MATH_DEFINES gives M_PI on Windows.
set_source_files_properties(${CORE_SOURCES} PROPERTIES COMPILE_DEFINITIONS "TEST=1;_USE_MATH_DEFINES")

target_sources(Shimmers PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    ${CORE_SOURCES})
target_include_directories(Shimmers PRIVATE ${CORE})

target_compile_definitions(Shimmers PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    SHIMMERS_MUSIC_EFFECT=$<BOOL:${SHIMMERS_MUSIC_EFFECT}>)

target_link_libraries(Shimmers
    PRIVATE ShimmersData juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags)

if(CMAKE_SYSTEM_NAME STREQUAL "iOS" AND SHIMMERS_TEAM_ID)
    set_target_properties(Shimmers Shimmers_AUv3 Shimmers_Standalone PROPERTIES
        XCODE_ATTRIBUTE_DEVELOPMENT_TEAM ${SHIMMERS_TEAM_ID}
        XCODE_ATTRIBUTE_CODE_SIGN_STYLE Automatic)
endif()
