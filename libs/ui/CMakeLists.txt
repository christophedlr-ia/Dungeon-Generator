cmake_minimum_required(VERSION 3.24)

project(dungeon-ui
    VERSION 0.1.0
    DESCRIPTION "Window, widgets and common ground of the dungeon editors"
    LANGUAGES CXX)

# --- Dependencies -------------------------------------------------------------
if(NOT TARGET dg::scene)
    add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/../render ${CMAKE_CURRENT_BINARY_DIR}/render)
endif()

# --- Library ------------------------------------------------------------------
add_library(dungeon-ui STATIC src/Camera.cpp src/Dialog.cpp src/Document.cpp src/Form.cpp src/MapWindow.cpp src/SidePanel.cpp src/TextField.cpp src/Theme.cpp
    src/Toolbar.cpp src/Trace.cpp src/Widgets.cpp)
add_library(dg::ui ALIAS dungeon-ui)
target_include_directories(dungeon-ui PUBLIC ${PROJECT_SOURCE_DIR}/include)
target_link_libraries(dungeon-ui PUBLIC dg::scene SFML::Graphics)
target_compile_features(dungeon-ui PUBLIC cxx_std_20)
target_compile_definitions(dungeon-ui PRIVATE DG_UI_ASSETS_DIR="${PROJECT_SOURCE_DIR}/assets")
set_target_properties(dungeon-ui PROPERTIES CXX_EXTENSIONS OFF)

if(MSVC)
    set(DG_UI_WARNINGS /W4 /permissive- /utf-8)
else()
    set(DG_UI_WARNINGS -Wall -Wextra -Wpedantic -Wshadow -Wconversion)
endif()
target_compile_options(dungeon-ui PRIVATE ${DG_UI_WARNINGS})

# Copies the fonts next to a program, so that it does not need the sources.
set(DG_UI_ASSETS_DIR ${PROJECT_SOURCE_DIR}/assets CACHE INTERNAL "")
function(dg_ui_copy_assets target)
    add_custom_command(TARGET ${target} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory ${DG_UI_ASSETS_DIR} $<TARGET_FILE_DIR:${target}>/assets
        COMMENT "Copying assets")
endfunction()

# --- Tests --------------------------------------------------------------------
option(DG_UI_TESTS "Build the tests of dungeon-ui" ${PROJECT_IS_TOP_LEVEL})
if(DG_UI_TESTS)
    enable_testing()
    foreach(name camera document field trace)
        add_executable(ui-${name}-test tests/${name}_test.cpp)
        target_link_libraries(ui-${name}-test PRIVATE dg::ui)
        set_target_properties(ui-${name}-test PROPERTIES CXX_EXTENSIONS OFF)
        target_compile_options(ui-${name}-test PRIVATE ${DG_UI_WARNINGS})
        add_test(NAME ui-${name} COMMAND ui-${name}-test)
    endforeach()
endif()
