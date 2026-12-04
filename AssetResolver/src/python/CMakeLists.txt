cmake_minimum_required(VERSION 3.26)

set(ADSK_AR_PYTHON_BINDING adskUsdAssetResolver)
set(ADSK_AR_PYTHON_TARGET _${ADSK_AR_PYTHON_BINDING})

file(GLOB_RECURSE ADSK_AR_PYTHON_HEADER_FILES "*.hpp" "*.h")
file(GLOB ADSK_AR_PYTHON_SOURCE_FILES LIST_DIRECTORIES false "*.cpp" "*.c" "*.hpp" "*.h")

source_group(TREE ${CMAKE_CURRENT_SOURCE_DIR} PREFIX "Header Files" FILES ${ADSK_AR_PYTHON_HEADER_FILES})
source_group(TREE ${CMAKE_CURRENT_SOURCE_DIR} PREFIX "Source Files" FILES ${ADSK_AR_PYTHON_SOURCE_FILES})

add_library(${ADSK_AR_PYTHON_TARGET} SHARED ${ADSK_AR_PYTHON_HEADER_FILES} ${ADSK_AR_PYTHON_SOURCE_FILES})

if(WIN32)
    set_target_properties(${ADSK_AR_PYTHON_TARGET} PROPERTIES SUFFIX ".pyd")
elseif(APPLE)
    set_target_properties(${ADSK_AR_PYTHON_TARGET} PROPERTIES SUFFIX ".so")
endif()
set_target_properties(${ADSK_AR_PYTHON_TARGET} PROPERTIES PREFIX "")

target_compile_definitions(${ADSK_AR_PYTHON_TARGET}
    PRIVATE
        BOOST_NS=PXR_INTERNAL_NS::pxr_boost
        MFB_PACKAGE_NAME=${ADSK_AR_PYTHON_BINDING}
        MFB_ALT_PACKAGE_NAME=${ADSK_AR_PYTHON_BINDING}
        MFB_PACKAGE_MODULE=${ADSK_AR_LIBNAME}
)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_compile_options(${ADSK_AR_PYTHON_TARGET} PRIVATE -Wno-deprecated)
endif()

target_link_libraries(${ADSK_AR_PYTHON_TARGET} PRIVATE
    ${ADSK_AR_LIBNAME}
    ar sdf python
    Python3::Python
)

configure_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/module.py.in
    ${CMAKE_CURRENT_BINARY_DIR}/module.py
)

if(ADSK_AR_TESTS)
    set(_adsk_ar_python_stage_dir "${CMAKE_BINARY_DIR}/bin/python/${ADSK_AR_LIBNAME}")
    add_custom_command(
        TARGET ${ADSK_AR_PYTHON_TARGET} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "${_adsk_ar_python_stage_dir}"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "$<TARGET_FILE:${ADSK_AR_PYTHON_TARGET}>"
            "${_adsk_ar_python_stage_dir}/"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_CURRENT_BINARY_DIR}/module.py"
            "${_adsk_ar_python_stage_dir}/__init__.py"
    )
endif()

if(WIN32)
    install(TARGETS ${ADSK_AR_PYTHON_TARGET} RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}/python/${ADSK_AR_LIBNAME})
    install(FILES $<TARGET_PDB_FILE:${ADSK_AR_PYTHON_TARGET}> DESTINATION ${CMAKE_INSTALL_BINDIR}/python/${ADSK_AR_LIBNAME} OPTIONAL)
    install(FILES ${CMAKE_CURRENT_BINARY_DIR}/module.py DESTINATION ${CMAKE_INSTALL_BINDIR}/python/${ADSK_AR_LIBNAME} RENAME "__init__.py")
else()
    install(TARGETS ${ADSK_AR_PYTHON_TARGET} LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}/python/${ADSK_AR_LIBNAME})
    install(FILES ${CMAKE_CURRENT_BINARY_DIR}/module.py DESTINATION ${CMAKE_INSTALL_LIBDIR}/python/${ADSK_AR_LIBNAME} RENAME "__init__.py")
endif()
