cmake_minimum_required(VERSION 3.24)

project(dungeon-map
    VERSION 0.1.0
    DESCRIPTION "Dungeon maps: model, JSON format, layers and anomalies"
    LANGUAGES CXX)

# --- Dependencies -------------------------------------------------------------
if(NOT TARGET dg::core)
    add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/../core ${CMAKE_CURRENT_BINARY_DIR}/core)
endif()
if(NOT TARGET nlohmann_json::nlohmann_json)
    include(FetchContent)
    FetchContent_Declare(nlohmann_json
        URL https://github.com/nlohmann/json/releases/download/v3.12.0/json.tar.xz
        URL_HASH SHA256=42f6e95cad6ec532fd372391373363b62a14af6d771056dbfc86160e6dfff7aa
        EXCLUDE_FROM_ALL
        SYSTEM)
    FetchContent_MakeAvailable(nlohmann_json)
endif()

# --- Library ------------------------------------------------------------------
add_library(dungeon-map STATIC src/Anomaly.cpp src/Edit.cpp src/Layer.cpp src/Map.cpp src/MapFile.cpp)
add_library(dg::map ALIAS dungeon-map)
target_include_directories(dungeon-map PUBLIC ${PROJECT_SOURCE_DIR}/include)
target_link_libraries(dungeon-map PUBLIC dg::core nlohmann_json::nlohmann_json)
target_compile_features(dungeon-map PUBLIC cxx_std_20)
set_target_properties(dungeon-map PROPERTIES CXX_EXTENSIONS OFF)

if(MSVC)
    set(DG_MAP_WARNINGS /W4 /permissive- /utf-8)
else()
    set(DG_MAP_WARNINGS -Wall -Wextra -Wpedantic -Wshadow -Wconversion)
endif()
target_compile_options(dungeon-map PRIVATE ${DG_MAP_WARNINGS})

# --- Tests --------------------------------------------------------------------
option(DG_MAP_TESTS "Build the tests of dungeon-map" ${PROJECT_IS_TOP_LEVEL})
if(DG_MAP_TESTS)
    enable_testing()
    foreach(name file layer anomaly edit)
        add_executable(map-${name}-test tests/${name}_test.cpp)
        target_link_libraries(map-${name}-test PRIVATE dg::map)
        set_target_properties(map-${name}-test PROPERTIES CXX_EXTENSIONS OFF)
        target_compile_options(map-${name}-test PRIVATE ${DG_MAP_WARNINGS})
        add_test(NAME map-${name} COMMAND map-${name}-test)
    endforeach()
endif()
