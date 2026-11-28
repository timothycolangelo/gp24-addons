cmake_minimum_required(VERSION 3.22)
project(MotoGP24AddonFramework VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(MAF_BUILD_TESTS "Build core unit tests" ON)
# The runtime needs Windows, MSVC and a UE4SS checkout (see docs/building.md).
option(MAF_BUILD_RUNTIME "Build the UE4SS runtime mod (Windows only)" OFF)

include(FetchContent)
FetchContent_Declare(nlohmann_json
    URL https://github.com/nlohmann/json/releases/download/v3.11.3/json.tar.xz
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
FetchContent_MakeAvailable(nlohmann_json)

# Engine-independent core: manifests, parameter store, discovery.
add_library(maf_core STATIC
    core/src/manifest.cpp
    core/src/parameter_store.cpp
    core/src/addon_registry.cpp)
target_include_directories(maf_core PUBLIC core/include)
target_link_libraries(maf_core PUBLIC nlohmann_json::nlohmann_json)
if(MSVC)
    target_compile_options(maf_core PRIVATE /W4 /permissive-)
else()
    target_compile_options(maf_core PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(MAF_BUILD_TESTS)
    enable_testing()
    add_executable(maf_core_tests core/tests/core_tests.cpp)
    target_link_libraries(maf_core_tests PRIVATE maf_core)
    target_compile_definitions(maf_core_tests PRIVATE MAF_REPO_ROOT="${CMAKE_SOURCE_DIR}")
    add_test(NAME maf_core_tests COMMAND maf_core_tests)
endif()

if(MAF_BUILD_RUNTIME)
    add_subdirectory(runtime)
endif()
