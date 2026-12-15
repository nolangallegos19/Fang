cmake_minimum_required(VERSION 3.22)

# Build a macOS binary that runs on macOS 11+ (Apple Silicon and Intel if you
# pass -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64").
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")

project(Fang VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ---------------------------------------------------------------------------
# JUCE: use a local checkout if you pass -DJUCE_DIR=/path/to/JUCE, otherwise
# download it automatically.
# ---------------------------------------------------------------------------
set(JUCE_DIR "" CACHE PATH "Optional path to a local JUCE checkout")

if(JUCE_DIR)
    add_subdirectory(${JUCE_DIR} ${CMAKE_BINARY_DIR}/JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG        8.0.15
        GIT_SHALLOW    ON)
    FetchContent_MakeAvailable(JUCE)
endif()

juce_add_plugin(Fang
    COMPANY_NAME                "Nolan Audio"
    BUNDLE_ID                   com.nolanaudio.fang
    PLUGIN_MANUFACTURER_CODE    Nlan
    PLUGIN_CODE                 Fang
    PRODUCT_NAME                "Fang"
    FORMATS                     VST3 AU Standalone
    IS_SYNTH                    FALSE
    NEEDS_MIDI_INPUT            FALSE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    VST3_CATEGORIES             Fx Dynamics
    AU_MAIN_TYPE                kAudioUnitType_Effect
    COPY_PLUGIN_AFTER_BUILD     TRUE)

target_sources(Fang PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/UI/HistoryDisplay.cpp
    Source/UI/GrMeter.cpp
    Source/UI/FangLookAndFeel.cpp)

target_include_directories(Fang PRIVATE Source)

target_compile_definitions(Fang PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(Fang
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# Optional offline DSP tests: cmake -B build -DFANG_BUILD_TESTS=ON
option(FANG_BUILD_TESTS "Build the offline DSP test executable" OFF)
if(FANG_BUILD_TESTS)
    juce_add_console_app(FangTests PRODUCT_NAME "FangTests")
    target_sources(FangTests PRIVATE
        tests/DspTests.cpp
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp
        Source/UI/HistoryDisplay.cpp
        Source/UI/GrMeter.cpp
        Source/UI/FangLookAndFeel.cpp)
    target_include_directories(FangTests PRIVATE Source)
    target_compile_definitions(FangTests PRIVATE
        JucePlugin_Name="Fang" JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1)
    target_link_libraries(FangTests PRIVATE
        juce::juce_audio_utils juce::juce_dsp
        juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
endif()
