cmake_minimum_required(VERSION 4.4)

project(invoiceinsight
        VERSION 1.0.0
        LANGUAGES C CXX
)

# Fucking MSVC
if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY
            "MultiThreaded$<$<CONFIG:Debug>:Debug>"
    )
endif()

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

include(FetchContent)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)

set(saucer_no_compiler_version_check ON CACHE BOOL "" FORCE)
set(saucer_static ON CACHE BOOL "" FORCE)
set(saucer_examples OFF CACHE BOOL "" FORCE)
set(saucer_tests OFF CACHE BOOL "" FORCE)
FetchContent_Declare(
        saucer
        GIT_REPOSITORY https://github.com/saucer/saucer.git
        GIT_TAG v8.0.5
        GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(saucer)

FetchContent_Declare(
        saucer-desktop
        GIT_REPOSITORY https://github.com/saucer/desktop.git
        GIT_TAG main
        GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(saucer-desktop)

set(LIBXML2_WITH_PROGRAMS OFF CACHE BOOL "" FORCE)
set(LIBXML2_WITH_TESTS OFF CACHE BOOL "" FORCE)
set(LIBXML2_WITH_DOCS OFF CACHE BOOL "" FORCE)
set(LIBXML2_WITH_PYTHON OFF CACHE BOOL "" FORCE)
set(LIBXML2_WITH_ICONV OFF CACHE BOOL "" FORCE)
set(LIBXML2_WITH_ICU OFF CACHE BOOL "" FORCE)
set(LIBXML2_WITH_ZLIB OFF CACHE BOOL "" FORCE)
set(LIBXML2_WITH_LZMA OFF CACHE BOOL "" FORCE)
set(LIBXML2_WITH_MODULES OFF CACHE BOOL "" FORCE)
set(LIBXML2_WITH_READLINE OFF CACHE BOOL "" FORCE)
set(LIBXML2_WITH_XPATH ON CACHE BOOL "" FORCE)
set(LIBXML2_WITH_THREADS ON CACHE BOOL "" FORCE)
FetchContent_Declare(
        libxml2
        GIT_REPOSITORY https://github.com/GNOME/libxml2.git
        GIT_TAG v2.15.4
        GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(libxml2)

FetchContent_Declare(
        simdjson
        GIT_REPOSITORY https://github.com/simdjson/simdjson.git
        GIT_TAG v5.0.0
        GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(simdjson)

set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
set(BUILD_STATIC_LIBS ON CACHE BOOL "" FORCE)
set(BUILD_DOC OFF CACHE BOOL "" FORCE)
set(USE_IMPLICIT_CRYPTO OFF CACHE BOOL "" FORCE)
set(REQUIRE_CRYPTO_NATIVE ON CACHE BOOL "" FORCE)
set(REQUIRE_CRYPTO_OPENSSL OFF CACHE BOOL "" FORCE)
set(REQUIRE_CRYPTO_GNUTLS OFF CACHE BOOL "" FORCE)
set(STATIC_JPEG ON CACHE BOOL "" FORCE)
set(ZOPFLI OFF CACHE BOOL "" FORCE)
FetchContent_Declare(
        qpdf
        GIT_REPOSITORY https://github.com/qpdf/qpdf.git
        GIT_TAG v12.4.2
        GIT_SHALLOW TRUE
        EXCLUDE_FROM_ALL
)
FetchContent_MakeAvailable(qpdf)
get_target_property(QPDF_LIBRARY_TYPE libqpdf TYPE)
if(NOT QPDF_LIBRARY_TYPE STREQUAL "STATIC_LIBRARY")
    message(FATAL_ERROR "Expected QPDF to be a static library")
endif()

if(WIN32)
    find_program(NPM_EXECUTABLE NAMES npm.cmd REQUIRED)
else()
    find_program(NPM_EXECUTABLE NAMES npm REQUIRED)
endif()

message(STATUS "Using npm: ${NPM_EXECUTABLE}")
set(FRONTEND_DIR "${CMAKE_CURRENT_SOURCE_DIR}/frontend")
set(FRONTEND_DIST_DIR "${FRONTEND_DIR}/dist")

execute_process(
        COMMAND ${NPM_EXECUTABLE} install
        WORKING_DIRECTORY ${FRONTEND_DIR}
        COMMAND_ERROR_IS_FATAL ANY
)

execute_process(
        COMMAND ${NPM_EXECUTABLE} run build
        WORKING_DIRECTORY ${FRONTEND_DIR}
        COMMAND_ERROR_IS_FATAL ANY
)

add_custom_target(frontend_build
        COMMAND ${NPM_EXECUTABLE} run build
        WORKING_DIRECTORY ${FRONTEND_DIR}
        COMMENT "Building frontend"
        VERBATIM
)

set(RESOURCES_DIR "${CMAKE_CURRENT_SOURCE_DIR}/resources")
set(GENERATED_DIR "${CMAKE_CURRENT_BINARY_DIR}/generated")

file(GLOB_RECURSE RESOURCE_FILES
        CONFIGURE_DEPENDS
        LIST_DIRECTORIES false
        RELATIVE "${RESOURCES_DIR}"
        "${RESOURCES_DIR}/*.json"
)

file(MAKE_DIRECTORY "${GENERATED_DIR}")

set(RESOURCE_HEADER [=[
#pragma once

#include <optional>
#include <string_view>

namespace InvoiceInsight::Resources {
    [[nodiscard]] inline std::optional<std::string_view> find(std::string_view filename) noexcept {
]=])

foreach(RESOURCE_FILE IN LISTS RESOURCE_FILES)
    set(RESOURCE_PATH "${RESOURCES_DIR}/${RESOURCE_FILE}")

    # Reconfigure automatically whenever an embedded JSON changes.
    set_property(DIRECTORY APPEND PROPERTY
            CMAKE_CONFIGURE_DEPENDS "${RESOURCE_PATH}"
    )

    # Embed bytes rather than large string literals for MSVC compatibility.
    file(READ "${RESOURCE_PATH}" RESOURCE_HEX HEX)
    string(REGEX REPLACE "(..)" "0x\\1,\n" RESOURCE_BYTES "${RESOURCE_HEX}")

    string(FIND "${RESOURCE_FILE}" ")II_RESOURCE\"" RESOURCE_DELIMITER_POS)

    if(NOT RESOURCE_DELIMITER_POS EQUAL -1)
        message(FATAL_ERROR "Resource filename contains reserved delimiter: ${RESOURCE_FILE}")
    endif()

    string(APPEND RESOURCE_HEADER
            "        if (filename == R\"II_RESOURCE(${RESOURCE_FILE})II_RESOURCE\") {\n"
            "            static constexpr unsigned char bytes[] = {\n"
            "${RESOURCE_BYTES}0x00\n"
            "            };\n"
            "            return std::string_view{reinterpret_cast<const char *>(bytes), sizeof(bytes) - 1};\n"
            "        }\n"
    )
endforeach()

string(APPEND RESOURCE_HEADER [=[
        return std::nullopt;
    }
}
]=])

file(CONFIGURE
        OUTPUT "${GENERATED_DIR}/resources.hpp"
        CONTENT "@RESOURCE_HEADER@"
        @ONLY
)

file(GLOB_RECURSE APPLICATION_SOURCES CONFIGURE_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cc"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/*.c"
)
add_executable(${PROJECT_NAME} ${APPLICATION_SOURCES})

if(APPLE)
    set(APP_ICON "${CMAKE_CURRENT_SOURCE_DIR}/assets/icon.icns")

    set_target_properties(invoiceinsight PROPERTIES
            MACOSX_BUNDLE TRUE
            MACOSX_BUNDLE_BUNDLE_NAME "InvoiceInsight"
            MACOSX_BUNDLE_GUI_IDENTIFIER "software.baig.oss.invoiceinsight"
            MACOSX_BUNDLE_ICON_FILE "icon.icns"
    )

    set_source_files_properties(${APP_ICON} PROPERTIES
            MACOSX_PACKAGE_LOCATION "Resources"
    )

    target_sources(invoiceinsight PRIVATE ${APP_ICON})
endif()
if(WIN32)
    enable_language(RC)

    target_sources(invoiceinsight PRIVATE
            "${CMAKE_CURRENT_SOURCE_DIR}/assets/icon.rc"
    )
endif()

add_dependencies(${PROJECT_NAME} frontend_build)

target_include_directories(${PROJECT_NAME} PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        "${GENERATED_DIR}"
)

saucer_embed(
        "${FRONTEND_DIST_DIR}"
        DESTINATION "${CMAKE_CURRENT_BINARY_DIR}/embedded"
        TARGET ${PROJECT_NAME}
)

add_dependencies(saucer_embedded_pre frontend_build)

target_link_libraries(${PROJECT_NAME} PRIVATE
        saucer::saucer
        saucer::desktop
        saucer::embedded
        LibXml2::LibXml2
        simdjson::simdjson
        libqpdf
)
