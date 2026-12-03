cmake_minimum_required(VERSION 3.21)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if ("${CMAKE_SYSTEM_NAME}" STREQUAL "iOS" OR IOS)
    set(CMAKE_OSX_ARCHITECTURES "arm64")
else()
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64")
endif()
set(CMAKE_CXX_VISIBILITY_PRESET hidden)

project(FPCounter VERSION 0.1.0)

# Add all source files inside src (recursively)
file(GLOB_RECURSE SOURCES CONFIGURE_DEPENDS src/*.cpp)

# Set up the mod binary
add_library(${PROJECT_NAME} SHARED ${SOURCES})

if (NOT DEFINED ENV{GEODE_SDK})
    message(FATAL_ERROR "Unable to find Geode SDK! Please define GEODE_SDK environment variable to point to Geode")
else()
    message(STATUS "Found Geode: $ENV{GEODE_SDK}")
endif()

add_subdirectory($ENV{GEODE_SDK} ${CMAKE_CURRENT_BINARY_DIR}/geode)

# Set up dependencies, resources, and link Geode.
setup_geode_mod(${PROJECT_NAME})

# v0.61.17: que clang muestre todos los errores de una vez (no solo los primeros 20)
if (CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    target_compile_options(${PROJECT_NAME} PRIVATE -ferror-limit=0)
endif()

# v0.55.0: Media Foundation (modo video) se carga solo al grabar: si el Windows no lo trae (ediciones N), el mod igual carga
if (WIN32)
    # v0.61.4: con el prefijo LINKER: CMake lo pasa bien tanto a link.exe (MSVC) como a clang (-Xlinker), que daba
    # "no such file or directory: /DELAYLOAD:mfplat.dll"
    target_link_options(${PROJECT_NAME} PRIVATE "LINKER:/DELAYLOAD:mfplat.dll" "LINKER:/DELAYLOAD:mfreadwrite.dll")
    if (MSVC)
        target_link_libraries(${PROJECT_NAME} delayimp)
    else()
        target_link_options(${PROJECT_NAME} PRIVATE "LINKER:delayimp.lib")
    endif()
endif()
