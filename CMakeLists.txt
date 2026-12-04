cmake_minimum_required(VERSION 3.26)

# Default 0.0.0 in-tree; set ADSK_AR_VERSION in CMakeLists.txt when publishing a GitHub release.
set(ADSK_AR_VERSION "0.5.0" CACHE STRING "Adsk USD Asset Resolver version (major.minor.patch[-suffix])")

if(ADSK_AR_VERSION MATCHES "^([0-9]+)\\.([0-9]+)\\.([0-9]+)(-(.+))?$")
    set(_adsk_ar_version_major ${CMAKE_MATCH_1})
    set(_adsk_ar_version_minor ${CMAKE_MATCH_2})
    set(_adsk_ar_version_patch ${CMAKE_MATCH_3})
    set(_adsk_ar_version_suffix "${CMAKE_MATCH_5}")
else()
    message(FATAL_ERROR "ADSK_AR_VERSION must be semver (e.g. 1.0.0 or 1.0.0-rc1), got: ${ADSK_AR_VERSION}")
endif()

project(AdskUsdAssetResolver
    VERSION ${_adsk_ar_version_major}.${_adsk_ar_version_minor}.${_adsk_ar_version_patch}
    LANGUAGES CXX
)

include(GNUInstallDirs)

set(ADSK_AR_VERSION_MAJOR ${PROJECT_VERSION_MAJOR})
set(ADSK_AR_VERSION_MINOR ${PROJECT_VERSION_MINOR})
set(ADSK_AR_VERSION_PATCH ${PROJECT_VERSION_PATCH})
set(ADSK_AR_VERSION_SUFFIX "${_adsk_ar_version_suffix}")
set(ADSK_AR_GIT_COMMIT_SHORT_HASH "")
find_package(Git QUIET)
if(Git_FOUND)
    execute_process(
        COMMAND ${GIT_EXECUTABLE} rev-parse --short HEAD
        WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
        OUTPUT_VARIABLE _adsk_ar_git_head
        OUTPUT_STRIP_TRAILING_WHITESPACE
        ERROR_QUIET
    )
    if(_adsk_ar_git_head)
        set(ADSK_AR_GIT_COMMIT_SHORT_HASH "${_adsk_ar_git_head}")
    endif()
endif()
if(ADSK_AR_GIT_COMMIT_SHORT_HASH STREQUAL "")
    set(ADSK_AR_FULL_VERSION "${ADSK_AR_VERSION}")
else()
    set(ADSK_AR_FULL_VERSION "${ADSK_AR_VERSION} [${ADSK_AR_GIT_COMMIT_SHORT_HASH}]")
endif()

# ---------------------------------------------------------------------------
# GitHub / open-source build (CMake + custom OpenUSD only).
# ---------------------------------------------------------------------------

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Side-by-side debug/release artifact names (matches open-source build layout).
set(CMAKE_DEBUG_POSTFIX "_debug")

get_property(ADSK_AR_MULTI_CONFIG GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
if(ADSK_AR_MULTI_CONFIG)
    set(CMAKE_CONFIGURATION_TYPES "Debug;Release;RelWithDebInfo" CACHE STRING "Build configurations" FORCE)
else()
    if(NOT CMAKE_BUILD_TYPE)
        set(CMAKE_BUILD_TYPE RelWithDebInfo CACHE STRING "Build type" FORCE)
    endif()
endif()

# MSVC: /Zc:inline- keeps ARCH_CONSTRUCTOR symbols required by USD plug-in registration.
# https://developercommunity.visualstudio.com/content/problem/914943/zcinline-removes-extern-symbols-inside-anonymous-n.html
if(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
    string(APPEND CMAKE_CXX_FLAGS_RELEASE " /Zc:inline-")
    string(APPEND CMAKE_CXX_FLAGS_RELWITHDEBINFO " /Zc:inline-")
endif()

if(CMAKE_GENERATOR_PLATFORM MATCHES Win32 OR CMAKE_SIZEOF_VOID_P EQUAL 4)
    message(FATAL_ERROR "Project does not support 32-bit builds. Pass '-A x64' on Windows.")
endif()

set(PXR_USD_LOCATION "" CACHE PATH "OpenUSD install prefix (the directory that contains `pxrConfig.cmake`)")
set(GTEST_LOCATION "" CACHE PATH "GoogleTest install prefix (must contain lib/cmake/GTest)")
set(QT6_LOCATION "" CACHE PATH "Qt 6 install prefix (e.g. C:/Qt/6.5.3/msvc2019_64)")

if(NOT PXR_USD_LOCATION)
    message(FATAL_ERROR "PXR_USD_LOCATION must point to a prebuilt OpenUSD install. See doc/build.md.")
endif()

option(ADSK_AR_TESTS "Build and run unit tests." OFF)
option(ADSK_AR_EXTENSIONS "Build Qt-based Asset Resolver Extensions." OFF)
option(BUILD_SHARED_LIBS "Build using shared libraries." ON)
option(BUILD_SAMPLES "Build sample plugins." OFF)

if(CMAKE_INSTALL_PREFIX_INITIALIZED_TO_DEFAULT)
    set(CMAKE_INSTALL_PREFIX "${CMAKE_BINARY_DIR}/install" CACHE PATH "Default install path." FORCE)
endif()

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")
if(ADSK_AR_MULTI_CONFIG)
    foreach(_cfg ${CMAKE_CONFIGURATION_TYPES})
        string(TOUPPER ${_cfg} _cfg_upper)
        set(CMAKE_RUNTIME_OUTPUT_DIRECTORY_${_cfg_upper} "${CMAKE_BINARY_DIR}/bin")
        set(CMAKE_LIBRARY_OUTPUT_DIRECTORY_${_cfg_upper} "${CMAKE_BINARY_DIR}/bin")
        set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY_${_cfg_upper} "${CMAKE_BINARY_DIR}/lib")
    endforeach()
endif()

list(APPEND CMAKE_PREFIX_PATH "${PXR_USD_LOCATION}")
find_package(pxr CONFIG REQUIRED PATHS ${PXR_USD_LOCATION})

if(ADSK_AR_TESTS)
    if(NOT GTEST_LOCATION)
        message(FATAL_ERROR "GTEST_LOCATION must point to a GoogleTest install when ADSK_AR_TESTS=ON. See doc/build.md.")
    endif()
    list(APPEND CMAKE_PREFIX_PATH "${GTEST_LOCATION}")
    find_package(GTest CONFIG REQUIRED)
    # Always run FindPython3 so Python3_EXECUTABLE/ROOT_DIR are set for CTest even when pxr
    # already exported Python3::Python (otherwise tests fail to load python3.dll on Windows).
    find_package(Python3 REQUIRED COMPONENTS Interpreter Development)
    include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/AdskOpenUsdPaths.cmake)

    set(ADSK_AR_TEST_RUNTIME_PATH_DIRS
        "${CMAKE_BINARY_DIR}/bin"
        "${PXR_USD_LOCATION}/bin"
        "${PXR_USD_LOCATION}/lib"
    )
    set(ADSK_AR_TEST_PLUGIN_PATH_DIRS
        "${CMAKE_BINARY_DIR}/bin"
        "${PXR_USD_LOCATION}/plugin/usd"
    )
    set(ADSK_AR_TEST_PYTHON_PATH_DIRS
        "${CMAKE_BINARY_DIR}/bin/python"
        "${CMAKE_BINARY_DIR}/install/bin/python"
    )
    adsk_ar_get_openusd_python_path_dirs("${PXR_USD_LOCATION}" _adsk_ar_usd_python_dirs)
    list(APPEND ADSK_AR_TEST_PYTHON_PATH_DIRS ${_adsk_ar_usd_python_dirs})
    include(CTest)
    enable_testing()
    include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/RegisterTest.cmake)
    adsk_ar_setup_ctest()
endif()

if(ADSK_AR_EXTENSIONS)
    if(NOT QT6_LOCATION)
        message(FATAL_ERROR "QT6_LOCATION must point to a Qt 6 install when ADSK_AR_EXTENSIONS=ON. See doc/build.md.")
    endif()
    list(APPEND CMAKE_PREFIX_PATH "${QT6_LOCATION}")
endif()

list(APPEND CMAKE_PREFIX_PATH "${CMAKE_BINARY_DIR}/cmake")

add_subdirectory(AssetResolver)

if(ADSK_AR_EXTENSIONS)
    add_subdirectory(AssetResolverExtensions)
endif()

if(BUILD_SAMPLES)
    if(NOT AR_SAMPLES_DIR)
        set(AR_SAMPLES_DIR "samples" CACHE STRING "Relative install path for sample plugins")
    endif()
    add_subdirectory(samples)
endif()

if(ADSK_AR_TESTS)
    adsk_ar_finalize_ctest_run_dependencies()
endif()

include(CMakePackageConfigHelpers)
write_basic_package_version_file(
    ${CMAKE_BINARY_DIR}/cmake/AdskUsdAssetResolverConfigVersion.cmake
    VERSION ${PROJECT_VERSION}
    COMPATIBILITY SameMajorVersion
)
configure_package_config_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/cmake/AdskUsdAssetResolverConfig.cmake.in
    ${CMAKE_BINARY_DIR}/cmake/AdskUsdAssetResolverConfig.cmake
    INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/AdskUsdAssetResolver
)
install(
    FILES
        ${CMAKE_BINARY_DIR}/cmake/AdskUsdAssetResolverConfig.cmake
        ${CMAKE_BINARY_DIR}/cmake/AdskUsdAssetResolverConfigVersion.cmake
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/AdskUsdAssetResolver
)

export(PACKAGE AdskUsdAssetResolver)
