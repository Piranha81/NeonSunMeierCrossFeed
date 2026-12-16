# ---------------------------------------------------------------------------
# crossfeed_tests – unit tests for the pure‑DSP library
# ---------------------------------------------------------------------------

include(../cmake/Catch2.cmake)

add_executable(crossfeed_tests
    dsp/MeierExtendedCrossfeedTests.cpp
)

target_link_libraries(crossfeed_tests PRIVATE
    crossfeed_dsp
    Catch2::Catch2WithMain
)

target_compile_features(crossfeed_tests PUBLIC cxx_std_20)

add_test(NAME crossfeed_tests COMMAND $<TARGET_FILE:crossfeed_tests>)

add_executable(crossfeed_proc_tests ProcessorStateTests.cpp)
target_link_libraries(crossfeed_proc_tests PRIVATE
    CrossfeedPlugin
    PluginResources
    crossfeed_dsp
    juce::juce_audio_processors
    Catch2::Catch2WithMain
)
if(MSVC)
    target_compile_options(crossfeed_proc_tests PRIVATE /utf-8)
endif()
add_test(NAME crossfeed_proc_tests COMMAND crossfeed_proc_tests)
