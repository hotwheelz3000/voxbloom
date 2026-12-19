cmake_minimum_required(VERSION 3.22)

project(VoxBloom VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(VOXBLOOM_BUILD_TESTS "Build the headless test runner" OFF)
set(VOXBLOOM_JUCE_PATH "" CACHE PATH "Path to a local JUCE checkout (leave empty to download JUCE 8.0.4)")

if(VOXBLOOM_JUCE_PATH)
    add_subdirectory(${VOXBLOOM_JUCE_PATH} ${CMAKE_BINARY_DIR}/JUCE)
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

juce_add_plugin(VoxBloom
    PRODUCT_NAME "VoxBloom"
    COMPANY_NAME "Hotwheelz Audio"
    COMPANY_WEBSITE "https://github.com/hotwheelz3000/voxbloom"
    BUNDLE_ID com.hotwheelzaudio.voxbloom
    VERSION ${PROJECT_VERSION}
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/../assets/icons/VoxBloom_1024.png"
    ICON_SMALL "${CMAKE_CURRENT_SOURCE_DIR}/../assets/icons/VoxBloom_512.png"
    PLUGIN_MANUFACTURER_CODE Hwlz
    PLUGIN_CODE Vxbm
    FORMATS ${VB_FORMATS}
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx Dynamics Reverb
    AU_MAIN_TYPE kAudioUnitType_Effect
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "VoxBloom's desktop app processes your microphone input in real time.")

set(VB_SOURCES
    src/PluginProcessor.cpp
    src/PluginEditor.cpp)

target_sources(VoxBloom PRIVATE ${VB_SOURCES})

set(VB_DEFS
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0)

target_compile_definitions(VoxBloom PUBLIC ${VB_DEFS})

target_link_libraries(VoxBloom
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

if(VOXBLOOM_BUILD_TESTS)
    juce_add_console_app(VoxBloomTests PRODUCT_NAME "VoxBloomTests")
    target_sources(VoxBloomTests PRIVATE tests/VoxBloomTests.cpp ${VB_SOURCES})
    target_compile_definitions(VoxBloomTests PRIVATE ${VB_DEFS} VOXBLOOM_TEST_BUILD=1)
    target_link_libraries(VoxBloomTests
        PRIVATE juce::juce_audio_utils juce::juce_dsp
        PUBLIC juce::juce_recommended_config_flags)
endif()
