cmake_minimum_required(VERSION 3.24)

project(dungeon-core
    VERSION 0.1.0
    DESCRIPTION "Geometry, grids and portable random numbers"
    LANGUAGES CXX)

# Headers only: nothing to compile, nothing to depend on.
add_library(dungeon-core INTERFACE)
add_library(dg::core ALIAS dungeon-core)
target_include_directories(dungeon-core INTERFACE ${PROJECT_SOURCE_DIR}/include)
target_compile_features(dungeon-core INTERFACE cxx_std_20)

option(DG_CORE_TESTS "Build the tests of dungeon-core" ${PROJECT_IS_TOP_LEVEL})
if(DG_CORE_TESTS)
    enable_testing()
    foreach(name geometry grid rng)
        add_executable(core-${name}-test tests/${name}_test.cpp)
        target_link_libraries(core-${name}-test PRIVATE dg::core)
        set_target_properties(core-${name}-test PROPERTIES CXX_EXTENSIONS OFF)
        if(MSVC)
            target_compile_options(core-${name}-test PRIVATE /W4 /permissive- /utf-8)
        else()
            target_compile_options(core-${name}-test PRIVATE -Wall -Wextra -Wpedantic -Wshadow -Wconversion)
        endif()
        add_test(NAME core-${name} COMMAND core-${name}-test)
    endforeach()
endif()
