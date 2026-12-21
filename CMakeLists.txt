cmake_minimum_required(VERSION 3.22)
project(AsteroidsOverdrive LANGUAGES CXX)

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

add_executable(asteroids_overdrive
    src/main.cpp src/game.cpp src/render.cpp src/audio.cpp)
target_link_libraries(asteroids_overdrive PRIVATE SFML::Graphics SFML::Audio)
if(MSVC)
    target_compile_options(asteroids_overdrive PRIVATE /W3)
else()
    target_compile_options(asteroids_overdrive PRIVATE -Wall -Wextra)
endif()
if(WIN32)
    # No console window behind the game on Windows
    set_property(TARGET asteroids_overdrive PROPERTY WIN32_EXECUTABLE TRUE)
    target_link_libraries(asteroids_overdrive PRIVATE SFML::Main)
endif()

# Put the font next to the executable
add_custom_command(TARGET asteroids_overdrive POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_SOURCE_DIR}/assets $<TARGET_FILE_DIR:asteroids_overdrive>/assets)
