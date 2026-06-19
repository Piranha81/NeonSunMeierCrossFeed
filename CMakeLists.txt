cmake_minimum_required(VERSION 3.22)

project(CrossfeedPlugin
    VERSION     1.0.0
    DESCRIPTION "Meier-style extended natural crossfeed for headphones"
    LANGUAGES   C CXX
)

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

juce_add_plugin(CrossfeedPlugin
    PRODUCT_NAME             "Meier Crossfeed"
    FORMATS                  VST3
    PLUGIN_MANUFACTURER_CODE NsMC
    COMPANY_NAME             "NeonSun"
    PLUGIN_CODE              CrFd
    VST3_CATEGORIES          Fx
    IS_SYNTH                 FALSE
    NEEDS_MIDI_INPUT         FALSE
    NEEDS_MIDI_OUTPUT        FALSE
    COPY_PLUGIN_AFTER_BUILD  TRUE
)

target_sources(CrossfeedPlugin PRIVATE
    src/plugin/PluginProcessor.h
    src/plugin/PluginProcessor.cpp
    src/plugin/PluginEditor.h
    src/plugin/PluginEditor.cpp
    src/ui/LookAndFeel.h
    src/ui/LookAndFeel.cpp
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

# =============================================================================
# Target 3: crossfeed_tests
# =============================================================================

add_subdirectory(tests)
