cmake_minimum_required(VERSION 3.26)

project(AdskUsdAssetResolverExtensions VERSION ${CMAKE_PROJECT_VERSION} LANGUAGES CXX)

set(ADSK_AR_EXTENSIONS_LIBNAME ${PROJECT_NAME})

file(GLOB_RECURSE ADSK_AR_EXTENSIONS_HEADER_FILES "include/*.hpp" "include/*.h")
file(GLOB_RECURSE ADSK_AR_EXTENSIONS_SOURCE_FILES LIST_DIRECTORIES false "src/*.cpp" "src/*.c" "src/*.hpp" "src/*.h")
list(FILTER ADSK_AR_EXTENSIONS_SOURCE_FILES EXCLUDE REGEX "/python/")
file(GLOB_RECURSE ADSK_AR_EXTENSIONS_UI_FILES LIST_DIRECTORIES false "src/*.ui")
file(GLOB_RECURSE ADSK_AR_EXTENSIONS_RESOURCE_FILES LIST_DIRECTORIES false "src/*.qrc")

source_group(TREE ${CMAKE_CURRENT_SOURCE_DIR}/include PREFIX "Header Files" FILES ${ADSK_AR_EXTENSIONS_HEADER_FILES})
source_group(TREE ${CMAKE_CURRENT_SOURCE_DIR}/src PREFIX "Source Files" FILES ${ADSK_AR_EXTENSIONS_SOURCE_FILES})

if(NOT TARGET Python3::Python)
    find_package(Python3 REQUIRED COMPONENTS Interpreter Development)
endif()

if(QT6_LOCATION)
    list(APPEND CMAKE_PREFIX_PATH "${QT6_LOCATION}")
endif()
find_package(Qt6 CONFIG REQUIRED COMPONENTS Core Gui Widgets LinguistTools)

configure_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/src/${ADSK_AR_EXTENSIONS_LIBNAME}Version.h.in
    ${CMAKE_CURRENT_BINARY_DIR}/exports/${ADSK_AR_EXTENSIONS_LIBNAME}/${ADSK_AR_EXTENSIONS_LIBNAME}Version.h
)

add_library(${ADSK_AR_EXTENSIONS_LIBNAME}
    ${ADSK_AR_EXTENSIONS_HEADER_FILES}
    ${ADSK_AR_EXTENSIONS_SOURCE_FILES}
    ${ADSK_AR_EXTENSIONS_UI_FILES}
    ${ADSK_AR_EXTENSIONS_RESOURCE_FILES}
)
add_library(AdskUsdAssetResolver::Extensions ALIAS ${ADSK_AR_EXTENSIONS_LIBNAME})

if(WIN32)
    target_compile_definitions(${ADSK_AR_EXTENSIONS_LIBNAME} PUBLIC NOMINMAX)
endif()
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_compile_options(${ADSK_AR_EXTENSIONS_LIBNAME} PRIVATE -Wno-deprecated)
endif()

target_compile_definitions(${ADSK_AR_EXTENSIONS_LIBNAME} PUBLIC BOOST_NS=PXR_INTERNAL_NS::pxr_boost)
target_compile_definitions(${ADSK_AR_EXTENSIONS_LIBNAME} PRIVATE QT_NO_KEYWORDS)

target_include_directories(${ADSK_AR_EXTENSIONS_LIBNAME} PRIVATE src)
target_include_directories(${ADSK_AR_EXTENSIONS_LIBNAME} PUBLIC
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
)

target_link_libraries(${ADSK_AR_EXTENSIONS_LIBNAME}
    PUBLIC AdskUsdAssetResolver Qt6::Widgets Qt6::Core Qt6::Gui
    PRIVATE Python3::Python
)

set_property(TARGET ${ADSK_AR_EXTENSIONS_LIBNAME} PROPERTY AUTOUIC ON)
set_property(TARGET ${ADSK_AR_EXTENSIONS_LIBNAME} PROPERTY AUTOMOC ON)
set_property(TARGET ${ADSK_AR_EXTENSIONS_LIBNAME} PROPERTY AUTORCC ON)

include(GenerateExportHeader)
generate_export_header(${ADSK_AR_EXTENSIONS_LIBNAME}
    EXPORT_FILE_NAME ${PROJECT_BINARY_DIR}/exports/${ADSK_AR_EXTENSIONS_LIBNAME}/${ADSK_AR_EXTENSIONS_LIBNAME}_export.h
)
target_include_directories(${ADSK_AR_EXTENSIONS_LIBNAME} PUBLIC
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
    $<BUILD_INTERFACE:${PROJECT_BINARY_DIR}/exports>
)

if(ADSK_AR_TESTS)
    find_package(Qt6 CONFIG REQUIRED COMPONENTS Test)
    set(ADSK_AR_EXTENSIONS_TESTSNAME ${ADSK_AR_EXTENSIONS_LIBNAME}_tests)
    file(GLOB_RECURSE TEST_SOURCES "tests/*.cpp" "tests/*.c" "tests/*.h" "tests/*.hpp" "tests/*.tpp")
    source_group(TREE ${CMAKE_CURRENT_SOURCE_DIR}/tests PREFIX "Source Files" FILES ${TEST_SOURCES})
    add_executable(${ADSK_AR_EXTENSIONS_TESTSNAME} ${TEST_SOURCES})
    target_link_libraries(${ADSK_AR_EXTENSIONS_TESTSNAME} PRIVATE
        ${ADSK_AR_EXTENSIONS_LIBNAME}
        GTest::gtest GTest::gtest_main
        Qt6::Widgets Qt6::Core Qt6::Gui Qt6::Test
        usd Python3::Python
        AdskUsdAssetResolver
    )
    add_dependencies(${ADSK_AR_EXTENSIONS_TESTSNAME} AdskUsdAssetResolver_test_data)

    set(_extensions_test_env "")
    set(_vs_debug_extra "")
    set(_qt_core_loc "")
    foreach(_qt_config RELEASE RELWITHDEBINFO DEBUG MINSIZEREL)
        get_target_property(_qt_core_loc Qt6::Core IMPORTED_LOCATION_${_qt_config})
        if(_qt_core_loc)
            break()
        endif()
    endforeach()
    if(NOT _qt_core_loc)
        get_target_property(_qt_core_loc Qt6::Core IMPORTED_LOCATION)
    endif()
    if(_qt_core_loc)
        get_filename_component(Qt6_BIN_DIR "${_qt_core_loc}" DIRECTORY)
        get_filename_component(Qt6_ROOT "${Qt6_BIN_DIR}/.." ABSOLUTE)
        set(_qt_frameworks_dir "")
        set(_qt_plugins_dir "")
        if(APPLE)
            set(_qt_search "${_qt_core_loc}")
            foreach(_unused RANGE 8)
                if(EXISTS "${_qt_search}/QtWidgets.framework")
                    set(_qt_frameworks_dir "${_qt_search}")
                    break()
                endif()
                get_filename_component(_qt_parent "${_qt_search}" DIRECTORY)
                if(_qt_parent STREQUAL _qt_search)
                    break()
                endif()
                set(_qt_search "${_qt_parent}")
            endforeach()
            if(NOT _qt_frameworks_dir AND Qt6_DIR)
                get_filename_component(_qt_pkg_lib "${Qt6_DIR}/../../lib" ABSOLUTE)
                if(EXISTS "${_qt_pkg_lib}/QtWidgets.framework")
                    set(_qt_frameworks_dir "${_qt_pkg_lib}")
                endif()
            endif()
            if(_qt_frameworks_dir)
                foreach(_plugins_candidate
                        "${_qt_frameworks_dir}/plugins"
                        "${_qt_frameworks_dir}/../plugins")
                    get_filename_component(_plugins_candidate "${_plugins_candidate}" ABSOLUTE)
                    if(EXISTS "${_plugins_candidate}/platforms")
                        set(_qt_plugins_dir "${_plugins_candidate}")
                        break()
                    endif()
                endforeach()
            endif()
        endif()
        if(WIN32)
            set(_extensions_test_env
                "PATH=path_list_prepend:${Qt6_BIN_DIR}"
                "QT_QPA_PLATFORM_PLUGIN_PATH=${Qt6_ROOT}/plugins/platforms"
            )
            list(APPEND _vs_debug_extra "QT_QPA_PLATFORM_PLUGIN_PATH=${Qt6_ROOT}/plugins/platforms")
        elseif(APPLE)
            if(_qt_frameworks_dir AND _qt_plugins_dir)
                set(_extensions_test_env
                    "DYLD_FRAMEWORK_PATH=path_list_prepend:${_qt_frameworks_dir}"
                    "QT_QPA_PLATFORM=offscreen"
                    "QT_QPA_PLATFORM_PLUGIN_PATH=${_qt_plugins_dir}/platforms"
                )
            else()
                message(WARNING
                    "Could not locate Qt framework/plugin directories for macOS tests "
                    "(QtCore at '${_qt_core_loc}')")
            endif()
        else()
            set(_extensions_test_env
                "LD_LIBRARY_PATH=path_list_prepend:${Qt6_BIN_DIR}"
                "QT_QPA_PLATFORM_PLUGIN_PATH=${Qt6_ROOT}/plugins/platforms"
                "QT_QPA_PLATFORM=offscreen"
            )
        endif()
    endif()

    adsk_ar_get_vs_debugger_env(_vs_debug_env EXTRA ${_vs_debug_extra})
    if(WIN32 AND Qt6_BIN_DIR)
        string(REGEX REPLACE "^PATH=" "PATH=${Qt6_BIN_DIR};" _vs_debug_env "${_vs_debug_env}")
    endif()
    set_target_properties(${ADSK_AR_EXTENSIONS_TESTSNAME} PROPERTIES
        VS_DEBUGGER_ENVIRONMENT "${_vs_debug_env}"
    )
    register_test(${ADSK_AR_EXTENSIONS_TESTSNAME} ENV ${_extensions_test_env})
endif()

add_subdirectory(src/python)

# Qt translations (lupdate / lrelease) — catalogs live in L10N/ (shipped from source tree).
set(ADSK_AR_L10N_DIR ${CMAKE_CURRENT_SOURCE_DIR}/L10N)
set(ADSK_AR_L10N_QM_DIR ${CMAKE_CURRENT_BINARY_DIR}/L10N)
set(ADSK_AR_L10N_MODULE_NAME AdskUsdAssetResolver)
string(TOLOWER ${ADSK_AR_L10N_MODULE_NAME} ADSK_AR_L10N_BASENAME)
set(ADSK_AR_TS_FILES
    ${ADSK_AR_L10N_DIR}/${ADSK_AR_L10N_BASENAME}_en_US.ts
)
set_source_files_properties(${ADSK_AR_TS_FILES}
    PROPERTIES OUTPUT_LOCATION "${ADSK_AR_L10N_QM_DIR}")
file(GLOB ADSK_AR_LUPDATE_PYTHON_SOURCES LIST_DIRECTORIES false
    "${CMAKE_CURRENT_SOURCE_DIR}/src/python/*.cpp")

qt_add_lupdate(${ADSK_AR_EXTENSIONS_LIBNAME}
    TS_FILES ${ADSK_AR_TS_FILES}
    SOURCES
        ${ADSK_AR_EXTENSIONS_SOURCE_FILES}
        ${ADSK_AR_EXTENSIONS_UI_FILES}
        ${ADSK_AR_LUPDATE_PYTHON_SOURCES}
    INCLUDE_DIRECTORIES
        ${CMAKE_CURRENT_SOURCE_DIR}/include
        ${CMAKE_CURRENT_SOURCE_DIR}/src
    OPTIONS
        -no-obsolete
)
add_custom_target(update-translations DEPENDS ${ADSK_AR_EXTENSIONS_LIBNAME}_lupdate)

if(Qt6_VERSION VERSION_GREATER_EQUAL "6.7.0")
    qt_add_lrelease(
        LRELEASE_TARGET ${ADSK_AR_EXTENSIONS_LIBNAME}_lrelease
        TS_FILES ${ADSK_AR_TS_FILES}
        QM_FILES_OUTPUT_VARIABLE ADSK_AR_QM_FILES
    )
else()
    qt_add_lrelease(${ADSK_AR_EXTENSIONS_LIBNAME}
        TS_FILES ${ADSK_AR_TS_FILES}
        QM_FILES_OUTPUT_VARIABLE ADSK_AR_QM_FILES
    )
endif()
add_custom_target(release-translations DEPENDS ${ADSK_AR_EXTENSIONS_LIBNAME}_lrelease)

set(ADSK_AR_L10N_QRC_BASENAME ${ADSK_AR_L10N_MODULE_NAME}_translations)
foreach(_qm_file IN LISTS ADSK_AR_QM_FILES)
    get_filename_component(_qm_stem "${_qm_file}" NAME_WE)
    string(REPLACE "${ADSK_AR_L10N_BASENAME}_" "" _locale "${_qm_stem}")
    set(_alias "${ADSK_AR_L10N_MODULE_NAME}_${_locale}.qm")
    set_source_files_properties("${_qm_file}" PROPERTIES QT_RESOURCE_ALIAS "${_alias}")
endforeach()
qt_add_resources(${ADSK_AR_EXTENSIONS_LIBNAME} ${ADSK_AR_L10N_QRC_BASENAME}
    PREFIX "/${ADSK_AR_L10N_MODULE_NAME}"
    FILES ${ADSK_AR_QM_FILES}
)
if(Qt6_VERSION VERSION_GREATER_EQUAL "6.7.0")
    add_dependencies(${ADSK_AR_EXTENSIONS_LIBNAME} ${ADSK_AR_EXTENSIONS_LIBNAME}_lrelease)
endif()
if(TARGET ${ADSK_AR_EXTENSIONS_LIBNAME}_autogen)
    add_dependencies(${ADSK_AR_EXTENSIONS_LIBNAME}_autogen ${ADSK_AR_EXTENSIONS_LIBNAME}_lrelease)
endif()

add_subdirectory(sandbox)

set(AR_EXTENSIONS_INCLUDE_INSTALL_DIR ${CMAKE_INSTALL_INCLUDEDIR}/${ADSK_AR_EXTENSIONS_LIBNAME} CACHE PATH "Header install dir")

install(TARGETS ${ADSK_AR_EXTENSIONS_LIBNAME}
    EXPORT AdskUsdAssetResolverExtensionsTargets
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    INCLUDES DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
)
if(WIN32)
    install(FILES $<TARGET_PDB_FILE:${ADSK_AR_EXTENSIONS_LIBNAME}> DESTINATION ${CMAKE_INSTALL_BINDIR} OPTIONAL)
endif()

install(DIRECTORY include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
install(FILES
    ${PROJECT_BINARY_DIR}/exports/${ADSK_AR_EXTENSIONS_LIBNAME}/${ADSK_AR_EXTENSIONS_LIBNAME}_export.h
    DESTINATION ${AR_EXTENSIONS_INCLUDE_INSTALL_DIR}
)
install(FILES
    ${PROJECT_BINARY_DIR}/exports/${ADSK_AR_EXTENSIONS_LIBNAME}/${ADSK_AR_EXTENSIONS_LIBNAME}Version.h
    DESTINATION ${AR_EXTENSIONS_INCLUDE_INSTALL_DIR}
)

install(EXPORT AdskUsdAssetResolverExtensionsTargets
    FILE AdskUsdAssetResolverExtensionsTargets.cmake
    NAMESPACE AdskUsdAssetResolver::
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/AdskUsdAssetResolver
    COMPONENT Extensions
)

export(EXPORT AdskUsdAssetResolverExtensionsTargets
    FILE ${CMAKE_BINARY_DIR}/cmake/AdskUsdAssetResolverExtensionsTargets.cmake
    NAMESPACE AdskUsdAssetResolver::
)
