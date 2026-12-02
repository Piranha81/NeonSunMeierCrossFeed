cmake_minimum_required(VERSION 3.22)

# Version injected by CI from the git tag (-DPLUGIN_VERSION=...);
# fallback keeps local builds unchanged.
if(NOT DEFINED PLUGIN_VERSION)
    set(PLUGIN_VERSION "1.0.0")
endif()

project(CrossfeedPlugin
    VERSION     ${PLUGIN_VERSION}
    DESCRIPTION "Meier-style extended natural crossfeed for headphones"
    LANGUAGES   C CXX
)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# ── C++20 ───────────────────────────────────────────────────────────────────
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# ── 64‑bit only ─────────────────────────────────────────────────────────────
if(CMAKE_SIZEOF_VOID_P EQUAL 4)
    message(FATAL_ERROR "CrossfeedPlugin requires a 64‑bit build. "
                        "Use a 64‑bit CMake generator (e.g. \"Visual Studio 17 2022\" with -A x64).")
endif()

# ── JUCE ────────────────────────────────────────────────────────────────────
list(APPEND CMAKE_MODULE_PATH "${CMAKE_SOURCE_DIR}/cmake")
include(JUCE)

# =============================================================================
# Target 1: crossfeed_dsp  (header-only, pure C++20, no JUCE dependency)
# =============================================================================

add_library(crossfeed_dsp INTERFACE)

target_include_directories(crossfeed_dsp INTERFACE
    $<BUILD_INTERFACE:${CMAKE_SOURCE_DIR}/src/dsp>
)

target_compile_features(crossfeed_dsp INTERFACE cxx_std_20)

target_sources(crossfeed_dsp INTERFACE
    ${CMAKE_SOURCE_DIR}/src/dsp/MeierExtendedCrossfeed.h
)

# =============================================================================
# Target 2: CrossfeedPlugin  (JUCE VST3 / AU plugin)
# =============================================================================

# FORMATS: VST3 is the shipped plugin; Standalone is the JUCE wrapper app
# used for rapid UI development/debug without a DAW. The Standalone target is
# CrossfeedPlugin_Standalone (an executable). COPY_PLUGIN_AFTER_BUILD only
# applies to plugin bundle formats (VST3/AU/...), never to the Standalone app,
# so it remains correctly limited to the VST3.
juce_add_plugin(CrossfeedPlugin
    PRODUCT_NAME             "Meier Crossfeed"
    FORMATS                  VST3 Standalone
    PLUGIN_MANUFACTURER_CODE NsMC
    COMPANY_NAME             "NeonSun"
    PLUGIN_CODE              CrFd
    VST3_CATEGORIES          Fx
    IS_SYNTH                 FALSE
    NEEDS_MIDI_INPUT         FALSE
    NEEDS_MIDI_OUTPUT        FALSE
    COPY_PLUGIN_AFTER_BUILD  TRUE
)

target_compile_definitions(CrossfeedPlugin PUBLIC
    JUCE_VST3_CAN_REPLACE_VST2=0
)

target_sources(CrossfeedPlugin PRIVATE
    src/plugin/PluginProcessor.h
    src/plugin/PluginProcessor.cpp
    src/plugin/PluginEditor.h
    src/plugin/PluginEditor.cpp
    src/ui/LookAndFeel.h
    src/ui/LookAndFeel.cpp
    src/ui/DebugOverlay.h
)

target_include_directories(CrossfeedPlugin PRIVATE
    ${CMAKE_SOURCE_DIR}/src/dsp
    ${CMAKE_SOURCE_DIR}/src/ui
    src/ui
)

juce_add_binary_data(PluginResources
    NAMESPACE BinaryData
    SOURCES
        ${CMAKE_SOURCE_DIR}/resources/NS_logo.svg
)

target_link_libraries(CrossfeedPlugin PRIVATE
    crossfeed_dsp
    PluginResources
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags
)

# -----------------------------------------------------------------------------
# Optional Debug-only UI layout overlay (editor size / mouse / child bounds).
# Disabled by default; only injected into the Standalone target and only in
# Debug. Has no effect on Release or VST3 builds and never touches the audio
# thread; the editor gates every hook behind #ifdef CROSSFEED_DEBUG_OVERLAY.
# -----------------------------------------------------------------------------
option(CROSSFEED_DEBUG_OVERLAY "Enable debug-only UI layout overlay (Standalone/Debug only)" OFF)

if(CROSSFEED_DEBUG_OVERLAY AND TARGET CrossfeedPlugin_Standalone)
    target_compile_definitions(CrossfeedPlugin_Standalone PRIVATE
        $<$<CONFIG:Debug>:CROSSFEED_DEBUG_OVERLAY=1>)
endif()

# The JUCE Standalone wrapper (juce_audio_plugin_client_Standalone.cpp) requires
# the juce_audio_utils + juce_audio_devices modules. We scope them to the
# Standalone target only, so the VST3 compile/link command line is unchanged.
if(TARGET CrossfeedPlugin_Standalone)
    target_link_libraries(CrossfeedPlugin_Standalone PRIVATE
        crossfeed_dsp
        PluginResources
        juce::juce_audio_utils
        juce::juce_audio_devices
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)
endif()

# =============================================================================
# Target 3: crossfeed_tests
# =============================================================================
enable_testing()

add_subdirectory(tests)
