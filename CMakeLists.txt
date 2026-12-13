cmake_minimum_required(VERSION 3.22)

project(BF50Plexi VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "Minimum macOS version")
set_property(GLOBAL PROPERTY USE_FOLDERS ON)

# JUCE: use the bundled checkout if present, otherwise fetch it.
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/JUCE/CMakeLists.txt")
    add_subdirectory(JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.4
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

# VST3 + Standalone everywhere, AU on macOS.
set(BF50_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND BF50_FORMATS AU)
endif()

juce_add_plugin(BF50Plexi
    COMPANY_NAME "OpenTube Audio"
    COMPANY_WEBSITE "https://example.com"
    BUNDLE_ID "com.opentubeaudio.bf50plexi"
    PLUGIN_MANUFACTURER_CODE Optb
    PLUGIN_CODE Bf50
    FORMATS ${BF50_FORMATS}
    PRODUCT_NAME "BF-50 Plexi"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "BF-50 Plexi needs audio input access to process your guitar signal from your audio interface."
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES "Fx" "Distortion" "Amp"
    AU_MAIN_TYPE "kAudioUnitType_Effect"
    DESCRIPTION "Circuit-modeled 1966 black-flag JTM50-style plexi amplifier")

target_sources(BF50Plexi PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/Presets.cpp
    Source/dsp/TubeModels.cpp
    Source/dsp/PlexiAmp.cpp
    Source/dsp/CabinetIR.cpp
    Source/ui/AmpLookAndFeel.cpp
    Source/ui/AmpHeadView.cpp
    Source/ui/CabPanel.cpp
    Source/ui/TunerView.cpp
    Source/ui/HeaderBar.cpp)

target_include_directories(BF50Plexi PRIVATE Source)

target_compile_definitions(BF50Plexi PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(BF50Plexi
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
