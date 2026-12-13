# The dungeon libraries, each in its own repository: Dungeon-Core, Dungeon-Algo,
# Dungeon-Map, Dungeon-Render and Dungeon-UI.
#
# They are downloaded from GitHub at a fixed version. To work on their sources
# instead, either give the directory which holds their checkouts side by side:
#
#     cmake -S . -B build -DDG_LIBS_DIR=..
#
# or point to one of them only, the usual way of FetchContent:
#
#     cmake -S . -B build -DFETCHCONTENT_SOURCE_DIR_DUNGEON_MAP=../Dungeon-Map
#
# The same copy of this file lives in every repository which needs one of them.

include_guard(DIRECTORY)
include(FetchContent)

set(DG_LIBS_DIR "" CACHE PATH "Directory holding local checkouts of the dungeon libraries (Dungeon-Core, Dungeon-Map...), used instead of downloading them")
set(DG_LIBS_URL "https://github.com/christophedlr-ia" CACHE STRING "Where the dungeon libraries are published")

# dg_use_library(Map v0.1.0) makes dg::map available, unless it already is: the
# first project to ask for a library chooses its version.
function(dg_use_library name version)
    string(TOLOWER "${name}" lower)
    if(TARGET dg::${lower})
        return()
    endif()
    set(content dungeon_${lower})
    string(TOUPPER "${content}" upper)
    if(NOT FETCHCONTENT_SOURCE_DIR_${upper} AND DG_LIBS_DIR)
        get_filename_component(local "${DG_LIBS_DIR}/Dungeon-${name}" ABSOLUTE BASE_DIR "${CMAKE_SOURCE_DIR}")
        if(NOT EXISTS "${local}/CMakeLists.txt")
            message(FATAL_ERROR "DG_LIBS_DIR: no Dungeon-${name} in ${DG_LIBS_DIR}")
        endif()
        set(FETCHCONTENT_SOURCE_DIR_${upper} "${local}")
    endif()
    if(FETCHCONTENT_SOURCE_DIR_${upper})
        message(STATUS "Dungeon-${name}: local sources in ${FETCHCONTENT_SOURCE_DIR_${upper}}")
    else()
        message(STATUS "Dungeon-${name}: ${version} from ${DG_LIBS_URL}")
    endif()
    FetchContent_Declare(${content}
        GIT_REPOSITORY ${DG_LIBS_URL}/Dungeon-${name}.git
        GIT_TAG ${version}
        GIT_SHALLOW ON
        EXCLUDE_FROM_ALL)
    FetchContent_MakeAvailable(${content})
endfunction()
