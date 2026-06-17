# Downloads Catch2 v3 via FetchContent if not already available.
#
# Provides the target:
#   Catch2::Catch2WithMain  — link against this for a standalone test executable

include(FetchContent)

set(CATCH2_VERSION 3.7.0)

FetchContent_Declare(
    Catch2
    GIT_REPOSITORY  https://github.com/catchorg/Catch2.git
    GIT_TAG         v${CATCH2_VERSION}
    GIT_SHALLOW     TRUE
)

# Prevent Catch2 from building its own tests
set(CATCH_BUILD_TESTING OFF CACHE BOOL "" FORCE)
set(CATCH_BUILD_EXAMPLES  OFF CACHE BOOL "" FORCE)

FetchContent_MakeAvailable(Catch2)
