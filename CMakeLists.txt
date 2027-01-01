cmake_minimum_required(VERSION 3.16)
project(libsgi VERSION 1.1.1 LANGUAGES C)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

option(LIBSGI_BUILD_SHARED "Build shared library" ON)
option(LIBSGI_BUILD_STATIC "Build static library" ON)
option(LIBSGI_BUILD_TESTS "Build unit tests" ON)

set(CMAKE_WINDOWS_EXPORT_ALL_SYMBOLS ON)

if(LIBSGI_BUILD_SHARED)
    add_library(sgi_shared SHARED src/sgi.c)
    add_library(libsgi::sgi ALIAS sgi_shared)
    set_target_properties(sgi_shared PROPERTIES
        OUTPUT_NAME sgi
        VERSION ${PROJECT_VERSION}
        SOVERSION ${PROJECT_VERSION_MAJOR}
        C_STANDARD 99
        C_STANDARD_REQUIRED ON
    )
    target_include_directories(sgi_shared PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
    )
endif()

if(LIBSGI_BUILD_STATIC)
    add_library(sgi_static STATIC src/sgi.c)
    if(NOT TARGET libsgi::sgi)
        add_library(libsgi::sgi ALIAS sgi_static)
    endif()
    set_target_properties(sgi_static PROPERTIES
        OUTPUT_NAME sgi
        C_STANDARD 99
        C_STANDARD_REQUIRED ON
    )
    target_include_directories(sgi_static PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
    )
endif()

# Enable strict warnings on our targets
foreach(tgt sgi_shared sgi_static)
    if(TARGET ${tgt})
        if(MSVC)
            target_compile_options(${tgt} PRIVATE /W4)
        else()
            target_compile_options(${tgt} PRIVATE -Wall -Wextra -Wpedantic)
        endif()
    endif()
endforeach()

# pkg-config and CMake package config
configure_file(cmake/libsgi.pc.in "${CMAKE_CURRENT_BINARY_DIR}/libsgi.pc" @ONLY)
configure_package_config_file(
    cmake/libsgiConfig.cmake.in
    "${CMAKE_CURRENT_BINARY_DIR}/libsgiConfig.cmake"
    INSTALL_DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/libsgi"
)
write_basic_package_version_file(
    "${CMAKE_CURRENT_BINARY_DIR}/libsgiConfigVersion.cmake"
    VERSION ${PROJECT_VERSION}
    COMPATIBILITY SameMajorVersion
)

if(LIBSGI_BUILD_TESTS)
    enable_testing()
    add_executable(test_sgi tests/test_sgi.c)
    set_target_properties(test_sgi PROPERTIES C_STANDARD 99 C_STANDARD_REQUIRED ON)
    target_link_libraries(test_sgi PRIVATE libsgi::sgi)
    add_test(NAME test_sgi COMMAND test_sgi)
endif()
