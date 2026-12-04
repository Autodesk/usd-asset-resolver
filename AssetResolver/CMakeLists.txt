cmake_minimum_required(VERSION 3.26)

project(AdskUsdAssetResolver VERSION 0.0.0 LANGUAGES CXX)

set(ADSK_AR_LIBNAME ${PROJECT_NAME})

file(GLOB_RECURSE ADSK_AR_HEADER_FILES "include/*.hpp" "include/*.h")
file(GLOB ADSK_AR_SOURCE_FILES LIST_DIRECTORIES false "src/*.cpp" "src/*.c" "src/*.hpp" "src/*.h")

source_group(TREE ${CMAKE_CURRENT_SOURCE_DIR}/include PREFIX "Header Files" FILES ${ADSK_AR_HEADER_FILES})
source_group(TREE ${CMAKE_CURRENT_SOURCE_DIR}/src PREFIX "Source Files" FILES ${ADSK_AR_SOURCE_FILES})

if(NOT TARGET Python3::Python)
    find_package(Python3 REQUIRED COMPONENTS Interpreter Development)
endif()

configure_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/src/${ADSK_AR_LIBNAME}Version.h.in
    ${CMAKE_CURRENT_BINARY_DIR}/exports/${ADSK_AR_LIBNAME}/${ADSK_AR_LIBNAME}Version.h
)

add_library(${ADSK_AR_LIBNAME} ${ADSK_AR_HEADER_FILES} ${ADSK_AR_SOURCE_FILES})
add_library(AdskUsdAssetResolver::Resolver ALIAS ${ADSK_AR_LIBNAME})

if(WIN32)
    target_compile_definitions(${ADSK_AR_LIBNAME} PUBLIC NOMINMAX)
endif()
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_compile_options(${ADSK_AR_LIBNAME} PRIVATE -Wno-deprecated)
endif()

target_compile_definitions(${ADSK_AR_LIBNAME} PUBLIC BOOST_NS=PXR_INTERNAL_NS::pxr_boost)

target_include_directories(${ADSK_AR_LIBNAME} PRIVATE src)
target_include_directories(${ADSK_AR_LIBNAME} PUBLIC
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
)

target_link_libraries(${ADSK_AR_LIBNAME}
    PUBLIC usd usdUtils
    PRIVATE Python3::Python
)

include(GenerateExportHeader)
generate_export_header(${ADSK_AR_LIBNAME}
    EXPORT_FILE_NAME ${PROJECT_BINARY_DIR}/exports/${ADSK_AR_LIBNAME}/${ADSK_AR_LIBNAME}_export.h
)
target_include_directories(${ADSK_AR_LIBNAME} PUBLIC
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
    $<BUILD_INTERFACE:${PROJECT_BINARY_DIR}/exports>
)

if(ADSK_AR_TESTS)
    set(ADSK_AR_TESTSNAME ${ADSK_AR_LIBNAME}_tests)
    file(GLOB_RECURSE TEST_SOURCES "tests/*.cpp" "tests/*.c" "tests/*.h" "tests/*.hpp" "tests/*.tpp")
    source_group(TREE ${CMAKE_CURRENT_SOURCE_DIR}/tests PREFIX "Source Files" FILES ${TEST_SOURCES})
    add_executable(${ADSK_AR_TESTSNAME} ${TEST_SOURCES})
    target_link_libraries(${ADSK_AR_TESTSNAME} PRIVATE
        ${ADSK_AR_LIBNAME}
        GTest::gtest GTest::gtest_main
        usd usdUtils ar sdf
        Python3::Python
    )
    add_custom_target(AdskUsdAssetResolver_test_data
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/data"
            "${CMAKE_BINARY_DIR}/data"
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/python"
            "${CMAKE_BINARY_DIR}/python/testenv"
        COMMENT "Copying AdskUsdAssetResolver test data"
    )
    add_dependencies(${ADSK_AR_TESTSNAME} AdskUsdAssetResolver_test_data)
    set_property(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR} PROPERTY VS_STARTUP_PROJECT ${ADSK_AR_TESTSNAME})
    adsk_ar_get_vs_debugger_env(_vs_debug_env)
    set_target_properties(${ADSK_AR_TESTSNAME} PROPERTIES
        VS_DEBUGGER_ENVIRONMENT "${_vs_debug_env}"
    )
    register_test(${ADSK_AR_TESTSNAME})
endif()

add_subdirectory(src/python)

if(ADSK_AR_TESTS)
    register_python_unittests(
        AdskUsdAssetResolver_python_tests
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/python"
        DEPENDS ${ADSK_AR_TESTSNAME}
        BUILD_DEPENDS _adskUsdAssetResolver
    )
endif()

set(AR_INCLUDE_INSTALL_DIR ${CMAKE_INSTALL_INCLUDEDIR}/${ADSK_AR_LIBNAME} CACHE PATH "Header install dir")

set(ASSET_RESOLVER_LIB_PREFIX "lib")
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    set(ASSET_RESOLVER_LIB_SUFFIX "so")
elseif(CMAKE_SYSTEM_NAME STREQUAL "Darwin")
    set(ASSET_RESOLVER_LIB_SUFFIX "dylib")
elseif(CMAKE_SYSTEM_NAME STREQUAL "Windows")
    set(ASSET_RESOLVER_LIB_SUFFIX "dll")
    set(ASSET_RESOLVER_LIB_PREFIX "")
endif()
set(ASSET_RESOLVER_NAME Adsk::UsdAssetResolver::Resolver)
set(ASSET_RESOLVER_LIB_NAME ${PROJECT_NAME})
set(PLUG_INFO_ROOT ".")
set(PLUG_INFO_RESOURCE_PATH "resources")
set(PLUG_INFO_LIBRARY_PATH ${ASSET_RESOLVER_LIB_PREFIX}${ASSET_RESOLVER_LIB_NAME}.${ASSET_RESOLVER_LIB_SUFFIX})
configure_file(plugInfo.json.in ${CMAKE_BINARY_DIR}/bin/plugInfo.json)

if(WIN32)
    install(FILES ${CMAKE_BINARY_DIR}/bin/plugInfo.json DESTINATION ${CMAKE_INSTALL_BINDIR})
else()
    install(FILES ${CMAKE_BINARY_DIR}/bin/plugInfo.json DESTINATION ${CMAKE_INSTALL_LIBDIR})
endif()

install(TARGETS ${ADSK_AR_LIBNAME}
    EXPORT AdskUsdAssetResolverTargets
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    INCLUDES DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
)
if(WIN32)
    install(FILES $<TARGET_PDB_FILE:${ADSK_AR_LIBNAME}> DESTINATION ${CMAKE_INSTALL_BINDIR} OPTIONAL)
endif()

install(FILES
    ${ADSK_AR_HEADER_FILES}
    ${PROJECT_BINARY_DIR}/exports/${ADSK_AR_LIBNAME}/${ADSK_AR_LIBNAME}_export.h
    DESTINATION ${AR_INCLUDE_INSTALL_DIR}
)
install(FILES
    ${PROJECT_BINARY_DIR}/exports/${ADSK_AR_LIBNAME}/${ADSK_AR_LIBNAME}Version.h
    DESTINATION ${AR_INCLUDE_INSTALL_DIR}
)

install(EXPORT AdskUsdAssetResolverTargets
    FILE AdskUsdAssetResolverResolverTargets.cmake
    NAMESPACE AdskUsdAssetResolver::
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/AdskUsdAssetResolver
    COMPONENT Resolver
)

export(EXPORT AdskUsdAssetResolverTargets
    FILE ${CMAKE_BINARY_DIR}/cmake/AdskUsdAssetResolverResolverTargets.cmake
    NAMESPACE AdskUsdAssetResolver::
)
