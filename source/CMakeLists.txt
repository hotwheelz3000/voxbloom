cmake_minimum_required(VERSION 3.22)

project(BeatBloom VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(BEATBLOOM_BUILD_TESTS "Build the headless test runner" OFF)
set(BEATBLOOM_JUCE_PATH "" CACHE PATH "Path to a local JUCE checkout (leave empty to download JUCE 8.0.4)")

if(BEATBLOOM_JUCE_PATH)
    add_subdirectory(${BEATBLOOM_JUCE_PATH} ${CMAKE_BINARY_DIR}/JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.4
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

if(APPLE)
    set(VB_FORMATS AU VST3 Standalone)
else()
    set(VB_FORMATS VST3 Standalone)
endif()

juce_add_plugin(BeatBloom
    PRODUCT_NAME "BeatBloom"
    COMPANY_NAME "Hotwheelz Audio"
    COMPANY_WEBSITE "https://github.com/hotwheelz3000/voxbloom"
    BUNDLE_ID com.hotwheelzaudio.beatbloom
    VERSION ${PROJECT_VERSION}
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/../assets/icons/BeatBloom_1024.png"
    ICON_SMALL "${CMAKE_CURRENT_SOURCE_DIR}/../assets/icons/BeatBloom_512.png"
    PLUGIN_MANUFACTURER_CODE Hwlz
    PLUGIN_CODE Btbm
    FORMATS ${VB_FORMATS}
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx Dynamics Distortion
    AU_MAIN_TYPE kAudioUnitType_Effect
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "BeatBloom's desktop app processes live audio input (drum machine, sampler, mic) in real time.")

set(VB_SOURCES
    src/PluginProcessor.cpp
    src/PluginEditor.cpp)

target_sources(BeatBloom PRIVATE ${VB_SOURCES})

set(VB_DEFS
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0)

target_compile_definitions(BeatBloom PUBLIC ${VB_DEFS})

target_link_libraries(BeatBloom
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

if(BEATBLOOM_BUILD_TESTS)
    juce_add_console_app(BeatBloomTests PRODUCT_NAME "BeatBloomTests")
    target_sources(BeatBloomTests PRIVATE tests/BeatBloomTests.cpp ${VB_SOURCES})
    target_compile_definitions(BeatBloomTests PRIVATE ${VB_DEFS} BEATBLOOM_TEST_BUILD=1)
    target_link_libraries(BeatBloomTests
        PRIVATE juce::juce_audio_utils juce::juce_dsp
        PUBLIC juce::juce_recommended_config_flags)
endif()

# ================================================================ ChopBloom (sample slicer instrument)
juce_add_plugin(ChopBloom
    PRODUCT_NAME "ChopBloom"
    COMPANY_NAME "Hotwheelz Audio"
    COMPANY_WEBSITE "https://github.com/hotwheelz3000/voxbloom"
    BUNDLE_ID com.hotwheelzaudio.chopbloom
    VERSION ${PROJECT_VERSION}
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/../assets/icons/ChopBloom_1024.png"
    ICON_SMALL "${CMAKE_CURRENT_SOURCE_DIR}/../assets/icons/ChopBloom_512.png"
    PLUGIN_MANUFACTURER_CODE Hwlz
    PLUGIN_CODE Chpb
    FORMATS ${VB_FORMATS}
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Instrument Sampler
    AU_MAIN_TYPE kAudioUnitType_MusicDevice)

set(CB_SOURCES
    chopbloom/src/Engine.cpp
    chopbloom/src/ChopProcessor.cpp
    chopbloom/src/ChopEditor.cpp)

target_sources(ChopBloom PRIVATE ${CB_SOURCES})
target_compile_definitions(ChopBloom PUBLIC ${VB_DEFS})
target_link_libraries(ChopBloom
    PRIVATE
        juce::juce_audio_utils
        juce::juce_gui_extra
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

if(BEATBLOOM_BUILD_TESTS)
    juce_add_console_app(ChopBloomTests PRODUCT_NAME "ChopBloomTests")
    target_sources(ChopBloomTests PRIVATE chopbloom/tests/ChopBloomTests.cpp ${CB_SOURCES})
    target_compile_definitions(ChopBloomTests PRIVATE ${VB_DEFS} CHOPBLOOM_TEST_BUILD=1 JUCE_MODAL_LOOPS_PERMITTED=1)
    target_link_libraries(ChopBloomTests
        PRIVATE juce::juce_audio_utils juce::juce_gui_extra
        PUBLIC juce::juce_recommended_config_flags)
endif()
