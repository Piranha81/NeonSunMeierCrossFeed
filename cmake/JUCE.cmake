# Locates JUCE and provides the `juce_add_plugin` command.
#
# The search order is:
#   1. JUCE_ROOT environment variable
#   2. JUCE_DIR environment variable
#   3. <project-root>/JUCE  (git submodule or manual install)
#   4. find_package(JUCE CONFIG)  (system‑wide install)
#
# After this file is included, the following targets are available:
#   juce::juce_recommended_plugin_flags

if(TARGET juce::juce_recommended_plugin_flags)
    return()
endif()

# ---- search for JUCE --------------------------------------------------------
foreach(hint IN ITEMS
        "$ENV{JUCE_ROOT}"
        "$ENV{JUCE_DIR}"
        "${CMAKE_SOURCE_DIR}/JUCE")
    if(EXISTS "${hint}/CMakeLists.txt" AND EXISTS "${hint}/modules")
        set(JUCE_ROOT "${hint}")
        break()
    endif()
endforeach()

if(JUCE_ROOT)
    # Add JUCE itself as a subdirectory so juce_add_plugin etc. are available.
    # JUCE's CMakeLists.txt will define the JUCE:: targets and the helper
    # functions, but will NOT build the JUCE library until we actually create
    # a target that links against it.
    add_subdirectory("${JUCE_ROOT}" "${CMAKE_BINARY_DIR}/JUCE")
else()
    find_package(JUCE CONFIG QUIET)
    if(NOT JUCE_FOUND)
        message(FATAL_ERROR
            "JUCE not found.\n"
            "  - Clone JUCE into ${CMAKE_SOURCE_DIR}/JUCE:\n"
            "      git clone https://github.com/juce-framework/JUCE.git\n"
            "  - Or set the JUCE_ROOT environment variable.\n"
            "  - Or install JUCE system-wide and run cmake again.")
    endif()
endif()
