cmake_minimum_required (VERSION 3.22)

project (ALPHA_JUNO_EDITOR VERSION 1.0.0 LANGUAGES C CXX)

set (CMAKE_CXX_STANDARD 17)
set (CMAKE_CXX_STANDARD_REQUIRED ON)

if (APPLE)
    set (CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "Minimum macOS version")
    # Universal binary by default (Apple Silicon + Intel). Override with -DCMAKE_OSX_ARCHITECTURES=arm64
    if (NOT CMAKE_OSX_ARCHITECTURES)
        set (CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "" FORCE)
    endif()
endif()

option (AJ_BUILD_PLUGIN "Build the JUCE plugin / standalone targets" ON)
option (AJ_BUILD_TESTS  "Build the core unit tests" ON)
set (AJ_JUCE_DIR "" CACHE PATH "Path to a local JUCE checkout (empty = download JUCE 8 with FetchContent)")

# ----------------------------------------------------------------------------------------
# Core library: protocol, parameter model, presets, randomizer, arpeggiator (no JUCE)
add_library (AlphaJunoCore STATIC
    Source/Core/Parameters.cpp
    Source/Core/Patch.cpp
    Source/Core/AlphaJunoProtocol.cpp
    Source/Core/Handshake.cpp
    Source/Core/Json.cpp
    Source/Core/Preset.cpp
    Source/Core/PresetLibrary.cpp
    Source/Core/FactoryPresets.cpp
    Source/Core/PatchTools.cpp
    Source/Arp/ArpTypes.cpp
    Source/Arp/AlphaJunoArpeggiator.cpp
    Source/Arp/PatternManager.cpp)
target_include_directories (AlphaJunoCore PUBLIC Source)
set_target_properties (AlphaJunoCore PROPERTIES POSITION_INDEPENDENT_CODE ON)
if (MSVC)
    target_compile_options (AlphaJunoCore PRIVATE /W4 /permissive-)
else()
    target_compile_options (AlphaJunoCore PRIVATE -Wall -Wextra)
endif()

if (AJ_BUILD_TESTS)
    enable_testing()
    add_executable (AlphaJunoCoreTests Tests/CoreTests.cpp)
    target_link_libraries (AlphaJunoCoreTests PRIVATE AlphaJunoCore)
    add_test (NAME AlphaJunoCoreTests COMMAND AlphaJunoCoreTests)
endif()

# ----------------------------------------------------------------------------------------
if (AJ_BUILD_PLUGIN)
    if (AJ_JUCE_DIR)
        add_subdirectory (${AJ_JUCE_DIR} JUCE)
    else()
        include (FetchContent)
        FetchContent_Declare (JUCE
            GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
            GIT_TAG 8.0.4
            GIT_SHALLOW ON)
        FetchContent_MakeAvailable (JUCE)
    endif()

    juce_add_plugin (AlphaJunoEditor
        COMPANY_NAME "Alpha Juno Editor"
        BUNDLE_ID "com.alphajunoeditor.professional"
        PRODUCT_NAME "Alpha Juno Editor"
        PLUGIN_MANUFACTURER_CODE Ajed
        PLUGIN_CODE Aj2e
        FORMATS AU VST3 Standalone
        # An instrument, so every host (Logic included) puts it on an instrument track and
        # sends it MIDI. It outputs silence: the Alpha Juno is the sound source.
        IS_SYNTH TRUE
        NEEDS_MIDI_INPUT TRUE
        NEEDS_MIDI_OUTPUT TRUE
        IS_MIDI_EFFECT FALSE
        EDITOR_WANTS_KEYBOARD_FOCUS TRUE
        COPY_PLUGIN_AFTER_BUILD FALSE
        VST3_CATEGORIES Instrument Tools
        AU_MAIN_TYPE kAudioUnitType_MusicDevice
        DESCRIPTION "Hardware editor, librarian and arpeggiator for the Roland Alpha Juno 2")

    target_sources (AlphaJunoEditor PRIVATE
        Source/Plugin/HardwareMidi.cpp
        Source/Plugin/PluginProcessor.cpp
        Source/Plugin/PluginEditor.cpp
        Source/GUI/AJLookAndFeel.cpp
        Source/GUI/Controls.cpp
        Source/GUI/EnvelopeEditor.cpp
        Source/GUI/BottomPanels.cpp
        Source/GUI/ArpPage.cpp)

    target_compile_definitions (AlphaJunoEditor PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_DISPLAY_SPLASH_SCREEN=0)

    target_link_libraries (AlphaJunoEditor
        PRIVATE
            AlphaJunoCore
            juce::juce_audio_utils
            juce::juce_audio_processors
            juce::juce_gui_extra
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_lto_flags
            juce::juce_recommended_warning_flags)

    if (AJ_BUILD_TESTS)
        # Plugin-level tests: instantiation, automation mapping, state, GUI resizing / high-DPI.
        # Needs a display (on headless Linux run ctest under xvfb-run).
        juce_add_console_app (AlphaJunoPluginTests PRODUCT_NAME "AlphaJunoPluginTests")
        target_sources (AlphaJunoPluginTests PRIVATE Tests/PluginTests.cpp)
        target_include_directories (AlphaJunoPluginTests PRIVATE Source)
        target_compile_definitions (AlphaJunoPluginTests PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
        target_link_libraries (AlphaJunoPluginTests PRIVATE AlphaJunoEditor AlphaJunoCore juce::juce_audio_utils)
        add_test (NAME AlphaJunoPluginTests COMMAND AlphaJunoPluginTests)
    endif()
endif()
