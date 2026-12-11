cmake_minimum_required(VERSION 3.24)

project(dungeon-algo
    VERSION 0.1.0
    DESCRIPTION "Generation algorithms over grids and graphs"
    LANGUAGES CXX)

# --- Dependencies -------------------------------------------------------------
if(NOT TARGET dg::core)
    add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/../core ${CMAKE_CURRENT_BINARY_DIR}/core)
endif()

# --- Library ------------------------------------------------------------------
add_library(dungeon-algo STATIC src/Aggregation.cpp src/Graph.cpp src/Mask.cpp src/Relief.cpp src/Rewrite.cpp src/Split.cpp
    src/Voronoi.cpp src/Wave.cpp)
add_library(dg::algo ALIAS dungeon-algo)
target_include_directories(dungeon-algo PUBLIC ${PROJECT_SOURCE_DIR}/include)
target_link_libraries(dungeon-algo PUBLIC dg::core)
target_compile_features(dungeon-algo PUBLIC cxx_std_20)
set_target_properties(dungeon-algo PROPERTIES CXX_EXTENSIONS OFF)

if(MSVC)
    set(DG_ALGO_WARNINGS /W4 /permissive- /utf-8)
else()
    set(DG_ALGO_WARNINGS -Wall -Wextra -Wpedantic -Wshadow -Wconversion)
endif()
target_compile_options(dungeon-algo PRIVATE ${DG_ALGO_WARNINGS})

# --- Tests --------------------------------------------------------------------
option(DG_ALGO_TESTS "Build the tests of dungeon-algo" ${PROJECT_IS_TOP_LEVEL})
if(DG_ALGO_TESTS)
    enable_testing()
    foreach(name grid graph growth)
        add_executable(algo-${name}-test tests/${name}_test.cpp)
        target_link_libraries(algo-${name}-test PRIVATE dg::algo)
        set_target_properties(algo-${name}-test PROPERTIES CXX_EXTENSIONS OFF)
        target_compile_options(algo-${name}-test PRIVATE ${DG_ALGO_WARNINGS})
        add_test(NAME algo-${name} COMMAND algo-${name}-test)
    endforeach()
endif()
