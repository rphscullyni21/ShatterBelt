cmake_minimum_required(VERSION 3.22)
project(Shatterbelt LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

# Use an installed SFML 3 if there is one, otherwise download and build it.
find_package(SFML 3 COMPONENTS Graphics Audio QUIET)
if(NOT SFML_FOUND)
    message(STATUS "SFML 3 not found - fetching it (first build takes a few minutes)")
    include(FetchContent)
    set(SFML_BUILD_NETWORK OFF CACHE BOOL "" FORCE)
    set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(SFML
        GIT_REPOSITORY https://github.com/SFML/SFML.git
        GIT_TAG 3.0.2
        GIT_SHALLOW ON
        SYSTEM)
    FetchContent_MakeAvailable(SFML)
endif()

set(SHATTERBELT_SOURCES
    src/main.cpp src/game.cpp src/render.cpp src/meta.cpp src/replay.cpp src/evolve.cpp src/tractor.cpp src/bosses2.cpp src/bosses3.cpp src/audio.cpp src/ads.cpp src/quests.cpp src/virus.cpp src/arcade.cpp src/cheats.cpp src/talk.cpp)
if(WIN32)
    list(APPEND SHATTERBELT_SOURCES packaging/shatterbelt.rc)   # gives the .exe its icon
endif()
add_executable(shatterbelt ${SHATTERBELT_SOURCES})
target_link_libraries(shatterbelt PRIVATE SFML::Graphics SFML::Audio)
if(MSVC)
    target_compile_options(shatterbelt PRIVATE /W3)
else()
    target_compile_options(shatterbelt PRIVATE -Wall -Wextra)
endif()
if(WIN32)
    # No console window behind the game on Windows
    set_property(TARGET shatterbelt PROPERTY WIN32_EXECUTABLE TRUE)
    target_link_libraries(shatterbelt PRIVATE SFML::Main)
endif()

# Put the font next to the executable
add_custom_command(TARGET shatterbelt POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_SOURCE_DIR}/assets $<TARGET_FILE_DIR:shatterbelt>/assets)
