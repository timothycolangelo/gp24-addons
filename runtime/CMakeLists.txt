# UE4SS C++ mod. Windows + MSVC only.
#
# VERIFY: UE4SS C++ mods are normally built inside a checkout of RE-UE4SS,
# which provides the `UE4SS` target. Point UE4SS_SOURCE_DIR at that checkout
# (see docs/building.md). Target names may differ between UE4SS releases.

if(NOT WIN32)
    message(FATAL_ERROR "The runtime only builds on Windows. Use MAF_BUILD_RUNTIME=OFF elsewhere.")
endif()

set(UE4SS_SOURCE_DIR "" CACHE PATH "Path to a RE-UE4SS checkout")
if(NOT UE4SS_SOURCE_DIR)
    message(FATAL_ERROR "Set -DUE4SS_SOURCE_DIR=<path to RE-UE4SS>")
endif()

if(NOT TARGET UE4SS)
    add_subdirectory(${UE4SS_SOURCE_DIR} ${CMAKE_BINARY_DIR}/ue4ss EXCLUDE_FROM_ALL)
endif()

add_library(AddonFramework SHARED
    src/mod.cpp
    src/menu.cpp
    src/runtime_state.cpp)
target_link_libraries(AddonFramework PRIVATE maf_core UE4SS)
set_target_properties(AddonFramework PROPERTIES OUTPUT_NAME "main")  # UE4SS loads dlls/main.dll
