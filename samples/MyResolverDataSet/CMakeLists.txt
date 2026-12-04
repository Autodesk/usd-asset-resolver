cmake_minimum_required(VERSION 3.26)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(MyResolverDataSetSample LANGUAGES CXX)
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(ADSK_AR_MYRESOLVERDATASET_TARGET MyResolverDataSet)

if(NOT AR_SAMPLES_DIR)
    set(AR_SAMPLES_DIR "samples")
endif()

set(PLUG_INFO_LIBRARY_PATH "${CMAKE_SHARED_LIBRARY_PREFIX}${ADSK_AR_MYRESOLVERDATASET_TARGET}${CMAKE_SHARED_LIBRARY_SUFFIX}")
configure_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/plugInfo.json.in
    ${CMAKE_CURRENT_BINARY_DIR}/plugInfo.json
)

if(NOT TARGET AdskUsdAssetResolver::Resolver)
    if(NOT CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
        message(FATAL_ERROR
            "Configure this sample from its source directory, or build it with -DBUILD_SAMPLES=ON "
            "as part of the main AdskUsdAssetResolver project.")
    endif()
    if(NOT PXR_USD_LOCATION)
        message(FATAL_ERROR "PXR_USD_LOCATION must point to a prebuilt OpenUSD install.")
    endif()
    list(APPEND CMAKE_PREFIX_PATH "${PXR_USD_LOCATION}")
    # Match plugin link libraries below (ar/sdf/tf). tf python alone does not define ar/sdf.
    find_package(pxr CONFIG REQUIRED PATHS "${PXR_USD_LOCATION}" COMPONENTS ar sdf tf)
    find_package(Python3 REQUIRED COMPONENTS Interpreter Development)
    find_package(AdskUsdAssetResolver REQUIRED COMPONENTS Resolver)
endif()

add_library(${ADSK_AR_MYRESOLVERDATASET_TARGET} SHARED MyResolverDataSet.cpp)

target_compile_definitions(${ADSK_AR_MYRESOLVERDATASET_TARGET}
    PRIVATE
        MFB_PACKAGE_NAME=${ADSK_AR_MYRESOLVERDATASET_TARGET}
        MFB_ALT_PACKAGE_NAME=${ADSK_AR_MYRESOLVERDATASET_TARGET}
)

target_link_libraries(${ADSK_AR_MYRESOLVERDATASET_TARGET} PRIVATE
    AdskUsdAssetResolver::Resolver
    ar sdf
)

set(_sample_stage_dir "${CMAKE_BINARY_DIR}/bin/samples/${ADSK_AR_MYRESOLVERDATASET_TARGET}")
get_property(_adsk_ar_multi_config GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
if(_adsk_ar_multi_config)
    foreach(_cfg ${CMAKE_CONFIGURATION_TYPES})
        string(TOUPPER ${_cfg} _cfg_upper)
        set_target_properties(${ADSK_AR_MYRESOLVERDATASET_TARGET} PROPERTIES
            RUNTIME_OUTPUT_DIRECTORY_${_cfg_upper} "${_sample_stage_dir}"
            LIBRARY_OUTPUT_DIRECTORY_${_cfg_upper} "${_sample_stage_dir}"
            ARCHIVE_OUTPUT_DIRECTORY_${_cfg_upper} "${_sample_stage_dir}"
        )
    endforeach()
else()
    set_target_properties(${ADSK_AR_MYRESOLVERDATASET_TARGET} PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${_sample_stage_dir}"
        LIBRARY_OUTPUT_DIRECTORY "${_sample_stage_dir}"
        ARCHIVE_OUTPUT_DIRECTORY "${_sample_stage_dir}"
    )
endif()
add_custom_command(
    TARGET ${ADSK_AR_MYRESOLVERDATASET_TARGET} POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory "${_sample_stage_dir}"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_CURRENT_BINARY_DIR}/plugInfo.json"
        "${_sample_stage_dir}/plugInfo.json"
)

install(TARGETS ${ADSK_AR_MYRESOLVERDATASET_TARGET}
    RUNTIME DESTINATION ${AR_SAMPLES_DIR}/${ADSK_AR_MYRESOLVERDATASET_TARGET}/
    LIBRARY DESTINATION ${AR_SAMPLES_DIR}/${ADSK_AR_MYRESOLVERDATASET_TARGET}/
    ARCHIVE DESTINATION ${AR_SAMPLES_DIR}/${ADSK_AR_MYRESOLVERDATASET_TARGET}/
)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/plugInfo.json
    DESTINATION ${AR_SAMPLES_DIR}/${ADSK_AR_MYRESOLVERDATASET_TARGET}/
)
