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

target_compile_definitions(CrossfeedPlugin PUBLIC
    JUCE_VST3_CAN_REPLACE_VST2=0
)

# Register with CTest
include(CTest)
add_test(NAME crossfeed_tests COMMAND crossfeed_tests)
