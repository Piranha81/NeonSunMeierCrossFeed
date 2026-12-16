cmake_minimum_required(VERSION 3.22)

include(cmake/NeonSunVersion.cmake)
include(cmake/NeonSunToolchain.cmake)

project(CrossfeedPlugin
    VERSION     ${NEONSUN_VERSION}
    DESCRIPTION "Meier-style extended natural crossfeed for headphones"
    LANGUAGES   C CXX
)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# ── C++20 ───────────────────────────────────────────────────────────────────
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(cmake/NeonSunPlatform.cmake)
list(APPEND CMAKE_MODULE_PATH "${PROJECT_SOURCE_DIR}/cmake")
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

set(neonsun_id com.neonsun.meiercrossfeed)
set(neonsun_lv2 urn:neonsun:plugin:meiercrossfeed)
set(neonsun_prefix NeonSunMeierCrossFeed)

juce_add_plugin(CrossfeedPlugin
    PRODUCT_NAME             "Meier Crossfeed"
    FORMATS                  ${plugin_formats}
    LV2URI                   "${neonsun_lv2}"
    PLUGIN_MANUFACTURER_CODE NsMC
    COMPANY_NAME             "NeonSun"
    PLUGIN_CODE              CrFd
    VST3_CATEGORIES          Fx
    IS_SYNTH                 FALSE
    NEEDS_MIDI_INPUT         FALSE
    NEEDS_MIDI_OUTPUT        FALSE
    COPY_PLUGIN_AFTER_BUILD  FALSE
)

target_compile_definitions(CrossfeedPlugin PUBLIC ${neonsun_juce_definitions})
if(MSVC)
    target_compile_options(CrossfeedPlugin PRIVATE /utf-8)
endif()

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
include(CTest)
if(BUILD_TESTING)
    add_subdirectory(tests)
endif()

if(NEONSUN_BUILD_CLAP)
    include(NeonSunCLAP)
    clap_juce_extensions_plugin(TARGET CrossfeedPlugin CLAP_ID "${neonsun_id}"
        CLAP_FEATURES audio-effect utility stereo)
    if(WIN32)
        target_link_libraries(CrossfeedPlugin_CLAP PRIVATE CrossfeedPlugin_rc_lib)
    endif()
endif()

set(neonsun_target CrossfeedPlugin)
include(NeonSunMetadata)
