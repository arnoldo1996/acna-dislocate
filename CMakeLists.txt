cmake_minimum_required(VERSION 3.22)

project(ACNA_DISLOCATE VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if (MSVC)
    add_compile_options(/utf-8)
endif()

# ---------------------------------------------------------------------------
# JUCE
#   Preferred: configure with -DJUCE_DIR="C:/path/to/JUCE"
#   Fallback : CMake downloads a pinned JUCE tag with FetchContent.
# ---------------------------------------------------------------------------
set(DISLOCATE_JUCE_TAG "8.0.6" CACHE STRING "JUCE git tag used by FetchContent")

if (DEFINED JUCE_DIR AND EXISTS "${JUCE_DIR}/CMakeLists.txt")
    message(STATUS "DISLOCATE: using local JUCE at ${JUCE_DIR}")
    add_subdirectory("${JUCE_DIR}" JUCE)
else()
    include(FetchContent)
    message(STATUS "DISLOCATE: fetching JUCE ${DISLOCATE_JUCE_TAG} (set -DJUCE_DIR to use a local copy)")
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG        ${DISLOCATE_JUCE_TAG}
        GIT_SHALLOW    TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

juce_add_plugin(DISLOCATE
    COMPANY_NAME              "ACNA Audio"
    BUNDLE_ID                 "audio.acna.dislocate"
    IS_SYNTH                  FALSE
    NEEDS_MIDI_INPUT          TRUE
    NEEDS_MIDI_OUTPUT         FALSE
    IS_MIDI_EFFECT            FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD   FALSE
    PLUGIN_MANUFACTURER_CODE  Acna
    PLUGIN_CODE               AcDl
    FORMATS                   VST3 Standalone
    PRODUCT_NAME              "ACNA DISLOCATE"
    DESCRIPTION "Granular manipulation, spectral warping and rhythmic disruption"
    PLUGIN_CATEGORY "Fx"
    VST3_CATEGORIES "Fx"
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/Assets/acna-icon.png"
    ICON_SMALL "${CMAKE_CURRENT_SOURCE_DIR}/Assets/acna-icon.png"
    )
target_sources(DISLOCATE PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginProcessor.h
    Source/PluginEditor.cpp
    Source/PluginEditor.h
    Source/Parameters.cpp
    Source/Parameters.h
    Source/Presets.cpp
    Source/Presets.h
    Source/dsp/CircularBuffer.cpp
    Source/dsp/CircularBuffer.h
    Source/dsp/BufferEngine.cpp
    Source/dsp/BufferEngine.h
    Source/dsp/Curve.cpp
    Source/dsp/Curve.h
    Source/dsp/FragmentEngine.cpp
    Source/dsp/FragmentEngine.h
    Source/dsp/ModulationEngine.cpp
    Source/dsp/ModulationEngine.h
    Source/dsp/PatternBank.cpp
    Source/dsp/PatternBank.h
    Source/dsp/ShaperEngine.cpp
    Source/dsp/ShaperEngine.h
    Source/dsp/SpectralEngine.cpp
    Source/dsp/SpectralEngine.h
    Source/dsp/WarpEngine.cpp
    Source/dsp/WarpEngine.h
    Source/dsp/DestroyEngine.cpp
    Source/dsp/DestroyEngine.h
    Source/ui/Controls.cpp
    Source/ui/Controls.h
    Source/ui/CurveEditor.cpp
    Source/ui/CurveEditor.h
    Source/ui/LookAndFeel.cpp
    Source/ui/LookAndFeel.h
    Source/ui/Pages.cpp
    Source/ui/Pages.h
    Source/ui/PresetBar.cpp
    Source/ui/PresetBar.h
    Source/ui/SpectrumDisplay.cpp
    Source/ui/SpectrumDisplay.h
    Source/ui/Theme.h
    Source/ui/WaveformDisplay.cpp
    Source/ui/WaveformDisplay.h)

target_include_directories(DISLOCATE PRIVATE Source)

target_compile_definitions(DISLOCATE PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_MODAL_LOOPS_PERMITTED=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_STRICT_REFCOUNTEDPOINTER=1)

target_link_libraries(DISLOCATE
    PRIVATE
        juce::juce_audio_utils
        juce::juce_audio_processors
        juce::juce_dsp
        juce::juce_gui_extra
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)

# ---------------------------------------------------------------------------
# Optional DSP smoke test (headless, no DAW required)
#   cmake -S . -B build -DDISLOCATE_BUILD_TESTS=ON
#   cmake --build build --target DislocateDspTest
#   ./build/DislocateDspTest_artefacts/DislocateDspTest.exe
# ---------------------------------------------------------------------------
option(DISLOCATE_BUILD_TESTS "Build the DISLOCATE DSP smoke test" OFF)

if (DISLOCATE_BUILD_TESTS)
    juce_add_console_app(DislocateDspTest PRODUCT_NAME "DislocateDspTest")

    target_sources(DislocateDspTest PRIVATE
        Tests/DspSmokeTest.cpp
        Source/dsp/BufferEngine.cpp
        Source/dsp/CircularBuffer.cpp
        Source/dsp/Curve.cpp
        Source/dsp/DestroyEngine.cpp
        Source/dsp/FragmentEngine.cpp
        Source/dsp/ModulationEngine.cpp
        Source/dsp/PatternBank.cpp
        Source/dsp/ShaperEngine.cpp
        Source/dsp/SpectralEngine.cpp
        Source/dsp/WarpEngine.cpp)

    target_include_directories(DislocateDspTest PRIVATE Source)

    target_compile_definitions(DislocateDspTest PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0)

    target_link_libraries(DislocateDspTest
        PRIVATE
            juce::juce_audio_formats
            juce::juce_data_structures
            juce::juce_dsp
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags)
endif()
