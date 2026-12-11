cmake_minimum_required(VERSION 3.24)

project(dungeon-generator
    VERSION 0.1.0
    DESCRIPTION "Seeded dark fantasy dungeon generator built with SFML"
    LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

# --- SFML 3.1 -----------------------------------------------------------------
include(FetchContent)
set(SFML_BUILD_NETWORK OFF CACHE BOOL "" FORCE)
set(SFML_BUILD_AUDIO OFF CACHE BOOL "" FORCE)
# Build SFML dependencies (FreeType, HarfBuzz...) from source so no development
# package is required on the system.
set(SFML_USE_SYSTEM_DEPS OFF CACHE BOOL "" FORCE)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
FetchContent_Declare(SFML
    GIT_REPOSITORY https://github.com/SFML/SFML.git
    GIT_TAG 3.1.0
    GIT_SHALLOW ON
    EXCLUDE_FROM_ALL
    SYSTEM)
FetchContent_MakeAvailable(SFML)
find_package(Threads REQUIRED)

if(MSVC)
    set(DG_WARNINGS /W4 /permissive- /utf-8)
else()
    set(DG_WARNINGS -Wall -Wextra -Wpedantic -Wshadow -Wconversion)
endif()

# --- Shared libraries ---------------------------------------------------------
enable_testing()
set(DG_CORE_TESTS ON CACHE BOOL "Build the tests of dungeon-core")
add_subdirectory(libs/core)
set(DG_ALGO_TESTS ON CACHE BOOL "Build the tests of dungeon-algo")
add_subdirectory(libs/algo)
set(DG_MAP_TESTS ON CACHE BOOL "Build the tests of dungeon-map")
add_subdirectory(libs/map)
set(DG_RENDER_TESTS ON CACHE BOOL "Build the tests of dungeon-render")
add_subdirectory(libs/render)
set(DG_UI_TESTS ON CACHE BOOL "Build the tests of dungeon-ui")
add_subdirectory(libs/ui)

# --- Generation library (no SFML dependency) ----------------------------------
file(GLOB DG_GEN_SOURCES CONFIGURE_DEPENDS
    ${CMAKE_SOURCE_DIR}/src/gen/*.cpp ${CMAKE_SOURCE_DIR}/src/gen/*.hpp)
add_library(dungeon-gen STATIC ${DG_GEN_SOURCES})
target_include_directories(dungeon-gen PUBLIC ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(dungeon-gen PUBLIC dg::algo dg::map)
target_compile_options(dungeon-gen PRIVATE ${DG_WARNINGS})
target_compile_definitions(dungeon-gen PRIVATE DG_VERSION="${PROJECT_VERSION}")

# --- Application --------------------------------------------------------------
file(GLOB_RECURSE DG_SOURCES CONFIGURE_DEPENDS
    ${CMAKE_SOURCE_DIR}/src/*.cpp ${CMAKE_SOURCE_DIR}/src/*.hpp)
list(FILTER DG_SOURCES EXCLUDE REGEX "/src/gen/")

add_executable(dungeon-generator ${DG_SOURCES})
target_link_libraries(dungeon-generator PRIVATE dungeon-gen dg::ui Threads::Threads)
target_compile_options(dungeon-generator PRIVATE ${DG_WARNINGS})
# Next to the executable, so that the build directory is self-contained.
dg_ui_copy_assets(dungeon-generator)

# --- Tests --------------------------------------------------------------------
add_executable(generator-test tests/generator_test.cpp)
target_link_libraries(generator-test PRIVATE dungeon-gen)
target_compile_options(generator-test PRIVATE ${DG_WARNINGS})
add_test(NAME generator COMMAND generator-test)

add_executable(portion-test tests/portion_test.cpp)
target_link_libraries(portion-test PRIVATE dungeon-gen)
target_compile_options(portion-test PRIVATE ${DG_WARNINGS})
add_test(NAME portion COMMAND portion-test)

add_executable(edit-test tests/edit_test.cpp)
target_link_libraries(edit-test PRIVATE dungeon-gen)
target_compile_options(edit-test PRIVATE ${DG_WARNINGS})
add_test(NAME edit COMMAND edit-test)
