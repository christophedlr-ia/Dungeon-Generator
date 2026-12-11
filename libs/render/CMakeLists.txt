cmake_minimum_required(VERSION 3.24)

project(dungeon-render
    VERSION 0.1.0
    DESCRIPTION "Drawing of the dungeon maps"
    LANGUAGES CXX)

# --- Dependencies -------------------------------------------------------------
foreach(lib core map)
    if(NOT TARGET dg::${lib})
        add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/../${lib} ${CMAKE_CURRENT_BINARY_DIR}/${lib})
    endif()
endforeach()
find_package(Threads REQUIRED)

if(MSVC)
    set(DG_RENDER_WARNINGS /W4 /permissive- /utf-8)
else()
    set(DG_RENDER_WARNINGS -Wall -Wextra -Wpedantic -Wshadow -Wconversion)
endif()

# --- Pictures: worked out by the processor, without any window ----------------
add_library(dungeon-render STATIC src/Draft.cpp src/Ground.cpp src/LightMap.cpp src/Props.cpp src/Sprite.cpp src/Walls.cpp)
add_library(dg::render ALIAS dungeon-render)
target_include_directories(dungeon-render PUBLIC ${PROJECT_SOURCE_DIR}/include)
target_link_libraries(dungeon-render PUBLIC dg::map Threads::Threads)
target_compile_features(dungeon-render PUBLIC cxx_std_20)
set_target_properties(dungeon-render PROPERTIES CXX_EXTENSIONS OFF)
target_compile_options(dungeon-render PRIVATE ${DG_RENDER_WARNINGS})

# --- Scene: these pictures on screen, with SFML -------------------------------
option(DG_RENDER_SCENE "Build dungeon-scene, which needs SFML" ON)
if(DG_RENDER_SCENE)
    if(NOT TARGET SFML::Graphics)
        include(FetchContent)
        set(SFML_BUILD_NETWORK OFF CACHE BOOL "" FORCE)
        set(SFML_BUILD_AUDIO OFF CACHE BOOL "" FORCE)
        set(SFML_USE_SYSTEM_DEPS OFF CACHE BOOL "" FORCE)
        set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
        FetchContent_Declare(SFML
            GIT_REPOSITORY https://github.com/SFML/SFML.git
            GIT_TAG 3.1.0
            GIT_SHALLOW ON
            EXCLUDE_FROM_ALL
            SYSTEM)
        FetchContent_MakeAvailable(SFML)
    endif()
    add_library(dungeon-scene STATIC scene/Atlas.cpp scene/Atlas.hpp scene/Effects.cpp scene/Scene.cpp)
    add_library(dg::scene ALIAS dungeon-scene)
    target_link_libraries(dungeon-scene PUBLIC dg::render SFML::Graphics)
    set_target_properties(dungeon-scene PROPERTIES CXX_EXTENSIONS OFF)
    target_compile_options(dungeon-scene PRIVATE ${DG_RENDER_WARNINGS})
endif()

# --- Tests --------------------------------------------------------------------
option(DG_RENDER_TESTS "Build the tests of dungeon-render" ${PROJECT_IS_TOP_LEVEL})
if(DG_RENDER_TESTS)
    enable_testing()
    foreach(name ground light sprite)
        add_executable(render-${name}-test tests/${name}_test.cpp)
        target_link_libraries(render-${name}-test PRIVATE dg::render)
        set_target_properties(render-${name}-test PROPERTIES CXX_EXTENSIONS OFF)
        target_compile_options(render-${name}-test PRIVATE ${DG_RENDER_WARNINGS})
        add_test(NAME render-${name} COMMAND render-${name}-test)
    endforeach()
endif()
