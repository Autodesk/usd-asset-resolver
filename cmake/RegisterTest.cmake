# Shared CTest helpers for AdskUsdAssetResolver.
#
# Configure these lists before including this file:
#   ADSK_AR_TEST_RUNTIME_PATH_DIRS  - native libs / DLL search (also prepended to PATH on Windows)
#   ADSK_AR_TEST_PLUGIN_PATH_DIRS   - PXR_PLUGINPATH_NAME entries
#   ADSK_AR_TEST_PYTHON_PATH_DIRS   - PYTHONPATH entries (include OpenUSD pxr via AdskOpenUsdPaths.cmake)
#   ADSK_AR_TEST_FRAMEWORK_PATH_DIRS - DYLD_FRAMEWORK_PATH entries (macOS only)
#
function(_adsk_ar_get_python_executable out_var)
    if(Python3_EXECUTABLE)
        set(${out_var} "${Python3_EXECUTABLE}" PARENT_SCOPE)
        return()
    endif()
    if(Python_EXECUTABLE)
        set(${out_var} "${Python_EXECUTABLE}" PARENT_SCOPE)
        return()
    endif()
    if(TARGET Python3::Interpreter)
        get_target_property(_py_loc Python3::Interpreter IMPORTED_LOCATION)
        if(NOT _py_loc OR _py_loc MATCHES "-NOTFOUND")
            get_target_property(_py_loc Python3::Interpreter IMPORTED_LOCATION_RELEASE)
        endif()
        if(_py_loc AND NOT _py_loc MATCHES "-NOTFOUND")
            set(${out_var} "${_py_loc}" PARENT_SCOPE)
            return()
        endif()
    endif()
    if(Python3_ROOT_DIR AND EXISTS "${Python3_ROOT_DIR}/python.exe")
        set(${out_var} "${Python3_ROOT_DIR}/python.exe" PARENT_SCOPE)
        return()
    endif()
    set(${out_var} "" PARENT_SCOPE)
endfunction()

# Windows DLL search paths for the Python used to link tests (python3.dll / python313.dll).
function(_adsk_ar_get_python_path_dirs out_var)
    set(_dirs "")
    _adsk_ar_get_python_executable(_python_exe)
    if(_python_exe)
        get_filename_component(_python_bin_dir "${_python_exe}" DIRECTORY)
        list(APPEND _dirs "${_python_bin_dir}")
    elseif(Python3_ROOT_DIR AND EXISTS "${Python3_ROOT_DIR}/python.exe")
        list(APPEND _dirs "${Python3_ROOT_DIR}")
    endif()
    if(WIN32)
        if(Python3_ROOT_DIR AND EXISTS "${Python3_ROOT_DIR}/DLLs")
            list(APPEND _dirs "${Python3_ROOT_DIR}/DLLs")
        elseif(Python_ROOT_DIR AND EXISTS "${Python_ROOT_DIR}/DLLs")
            list(APPEND _dirs "${Python_ROOT_DIR}/DLLs")
        endif()
        if(DEFINED Python3_RUNTIME_LIBRARY AND Python3_RUNTIME_LIBRARY)
            get_filename_component(_python_rt_dir "${Python3_RUNTIME_LIBRARY}" DIRECTORY)
            list(APPEND _dirs "${_python_rt_dir}")
        endif()
    endif()
    if(_dirs)
        list(REMOVE_DUPLICATES _dirs)
    endif()
    set(${out_var} ${_dirs} PARENT_SCOPE)
endfunction()

function(_adsk_ar_get_lib_path_var out_var)
    if(WIN32)
        set(${out_var} PATH PARENT_SCOPE)
    elseif(APPLE)
        set(${out_var} DYLD_LIBRARY_PATH PARENT_SCOPE)
    else()
        set(${out_var} LD_LIBRARY_PATH PARENT_SCOPE)
    endif()
endfunction()

function(_adsk_ar_test_env_modifications out_var)
    cmake_parse_arguments(_arg "" "" "ENV" ${ARGN})

    _adsk_ar_get_lib_path_var(_lib_path_var)
    set(_mods "")

    foreach(_dir IN LISTS ADSK_AR_TEST_RUNTIME_PATH_DIRS)
        if(_dir)
            list(APPEND _mods "${_lib_path_var}=path_list_prepend:${_dir}")
        endif()
    endforeach()

    if(WIN32)
        _adsk_ar_get_python_path_dirs(_python_path_dirs)
        foreach(_dir IN LISTS _python_path_dirs)
            list(APPEND _mods "PATH=path_list_prepend:${_dir}")
        endforeach()
    else()
        _adsk_ar_get_python_executable(_python_exe)
        if(_python_exe)
            if(Python3_LIBRARY)
                get_filename_component(_python_lib_dir "${Python3_LIBRARY}" DIRECTORY)
                list(APPEND _mods "${_lib_path_var}=path_list_prepend:${_python_lib_dir}")
            elseif(Python_LIBRARY)
                get_filename_component(_python_lib_dir "${Python_LIBRARY}" DIRECTORY)
                list(APPEND _mods "${_lib_path_var}=path_list_prepend:${_python_lib_dir}")
            elseif(Python3_ROOT_DIR AND EXISTS "${Python3_ROOT_DIR}/lib")
                list(APPEND _mods "${_lib_path_var}=path_list_prepend:${Python3_ROOT_DIR}/lib")
            elseif(Python_ROOT_DIR AND EXISTS "${Python_ROOT_DIR}/lib")
                list(APPEND _mods "${_lib_path_var}=path_list_prepend:${Python_ROOT_DIR}/lib")
            endif()
        endif()
    endif()

    foreach(_dir IN LISTS ADSK_AR_TEST_PLUGIN_PATH_DIRS)
        if(_dir)
            list(APPEND _mods "PXR_PLUGINPATH_NAME=path_list_prepend:${_dir}")
        endif()
    endforeach()

    if(APPLE)
        foreach(_dir IN LISTS ADSK_AR_TEST_FRAMEWORK_PATH_DIRS)
            if(_dir)
                list(APPEND _mods "DYLD_FRAMEWORK_PATH=path_list_prepend:${_dir}")
            endif()
        endforeach()
    endif()

    # Build-tree python dirs may not exist yet at configure time.
    foreach(_dir IN LISTS ADSK_AR_TEST_PYTHON_PATH_DIRS)
        if(_dir)
            list(APPEND _mods "PYTHONPATH=path_list_prepend:${_dir}")
        endif()
    endforeach()

    foreach(_entry IN LISTS _arg_ENV)
        if(_entry MATCHES "^([^=]+)=path_list_prepend:(.*)$")
            list(APPEND _mods "${CMAKE_MATCH_1}=path_list_prepend:${CMAKE_MATCH_2}")
        elseif(_entry MATCHES "^([^=]+)=(.*)$")
            list(APPEND _mods "${CMAKE_MATCH_1}=set:${CMAKE_MATCH_2}")
        endif()
    endforeach()

    set(${out_var} ${_mods} PARENT_SCOPE)
endfunction()

function(_adsk_ar_apply_test_environment test_name)
    cmake_parse_arguments(_arg "" "" "ENV" ${ARGN})
    _adsk_ar_test_env_modifications(_mods ENV ${_arg_ENV})
    set_tests_properties(${test_name} PROPERTIES ENVIRONMENT_MODIFICATION "${_mods}")
endfunction()

# Remove -C <cfg> or -C<cfg> from a ctest argument list (multi-config uses the build configuration).
function(_adsk_ar_strip_ctest_config_args input out_var stripped_var)
    set(_out "")
    set(_stripped FALSE)
    set(_skip_next FALSE)
    foreach(_item IN LISTS input)
        if(_skip_next)
            set(_skip_next FALSE)
            set(_stripped TRUE)
            continue()
        endif()
        if(_item STREQUAL "-C")
            set(_skip_next TRUE)
            set(_stripped TRUE)
        elseif(_item MATCHES "^-C.+")
            set(_stripped TRUE)
        else()
            list(APPEND _out "${_item}")
        endif()
    endforeach()
    set(${out_var} ${_out} PARENT_SCOPE)
    set(${stripped_var} ${_stripped} PARENT_SCOPE)
endfunction()

function(adsk_ar_setup_ctest)
    file(WRITE "${CMAKE_BINARY_DIR}/CTestCustom.cmake" [[
set(CTEST_CUSTOM_MAXIMUM_PASSED_TEST_OUTPUT_SIZE 0)
set(CTEST_CUSTOM_MAXIMUM_FAILED_TEST_OUTPUT_SIZE 0)
]])

    # Do not put -C in CMAKE_CTEST_ARGUMENTS: on multi-config generators RUN_TESTS already
    # passes -C $(Configuration), and a second -C overrides the active build configuration.
    set(_default_ctest_args -V --output-on-failure)

    set(_needs_cache_update FALSE)
    if(NOT CMAKE_CTEST_ARGUMENTS)
        set(_needs_cache_update TRUE)
        set(_ctest_args ${_default_ctest_args})
    else()
        set(_ctest_args ${CMAKE_CTEST_ARGUMENTS})
        _adsk_ar_strip_ctest_config_args("${_ctest_args}" "_ctest_args" "_stripped_c")
        if(_stripped_c)
            if(NOT _ctest_args)
                set(_ctest_args ${_default_ctest_args})
            endif()
            set(_needs_cache_update TRUE)
            message(STATUS
                "ADSK_AR: Removed -C from CMAKE_CTEST_ARGUMENTS; "
                "multi-config CTest uses the active build configuration "
                "(adsk_ar_run_tests, RUN_TESTS). Cache entry updated.")
        endif()
    endif()

    if(_needs_cache_update)
        set(CMAKE_CTEST_ARGUMENTS ${_ctest_args}
            CACHE STRING "Default arguments for ctest and cmake --build ... --target RUN_TESTS"
            FORCE)
    endif()
endfunction()

# Build a VS_DEBUGGER_ENVIRONMENT string from ADSK_AR_TEST_* path lists (Windows only).
# Optional EXTRA entries append additional KEY=VALUE lines (e.g. QT_QPA_PLATFORM_PLUGIN_PATH).
function(adsk_ar_get_vs_debugger_env out_var)
    cmake_parse_arguments(_arg "" "" "EXTRA" ${ARGN})

    if(NOT WIN32)
        set(${out_var} "" PARENT_SCOPE)
        return()
    endif()

    set(_path_dirs ${ADSK_AR_TEST_RUNTIME_PATH_DIRS})
    _adsk_ar_get_python_path_dirs(_python_path_dirs)
    list(APPEND _path_dirs ${_python_path_dirs})
    if(_path_dirs)
        list(REMOVE_DUPLICATES _path_dirs)
    endif()

    set(_path_joined "")
    foreach(_dir IN LISTS _path_dirs)
        if(_dir)
            if(_path_joined STREQUAL "")
                set(_path_joined "${_dir}")
            else()
                set(_path_joined "${_path_joined};${_dir}")
            endif()
        endif()
    endforeach()

    set(_plugin_joined "")
    foreach(_dir IN LISTS ADSK_AR_TEST_PLUGIN_PATH_DIRS)
        if(_dir)
            if(_plugin_joined STREQUAL "")
                set(_plugin_joined "${_dir}")
            else()
                set(_plugin_joined "${_plugin_joined};${_dir}")
            endif()
        endif()
    endforeach()

    set(_env "PATH=${_path_joined};$(PATH)\nPXR_PLUGINPATH_NAME=${_plugin_joined}")
    foreach(_extra IN LISTS _arg_EXTRA)
        if(_extra)
            set(_env "${_env}\n${_extra}")
        endif()
    endforeach()
    set(${out_var} "${_env}" PARENT_SCOPE)
endfunction()

# CMake's CTest driver target: RUN_TESTS (Visual Studio) or test (Ninja, Unix Makefiles).
function(adsk_ar_get_ctest_run_target out_var)
    if(TARGET RUN_TESTS)
        set(${out_var} RUN_TESTS PARENT_SCOPE)
    elseif(TARGET test)
        set(${out_var} test PARENT_SCOPE)
    else()
        set(${out_var} "" PARENT_SCOPE)
    endif()
endfunction()

function(adsk_ar_add_ctest_run_dependencies)
    if(NOT ARGN)
        return()
    endif()
    get_property(_existing GLOBAL PROPERTY ADSK_AR_CTEST_RUN_DEPS)
    if(_existing)
        set_property(GLOBAL APPEND PROPERTY ADSK_AR_CTEST_RUN_DEPS ${ARGN})
    else()
        set_property(GLOBAL PROPERTY ADSK_AR_CTEST_RUN_DEPS ${ARGN})
    endif()
endfunction()

function(adsk_ar_finalize_ctest_run_dependencies)
    get_property(_deps GLOBAL PROPERTY ADSK_AR_CTEST_RUN_DEPS)
    if(NOT _deps)
        return()
    endif()
    list(REMOVE_DUPLICATES _deps)

    if(NOT TARGET adsk_ar_test_deps)
        add_custom_target(adsk_ar_test_deps COMMENT "Build registered CTest executables and modules")
    endif()
    add_dependencies(adsk_ar_test_deps ${_deps})

    # RUN_TESTS / test are generator-defined and usually do not exist as CMake targets during
    # configure, so add_dependencies on them is best-effort only.
    adsk_ar_get_ctest_run_target(_ctest_run_target)
    if(_ctest_run_target)
        add_dependencies(${_ctest_run_target} adsk_ar_test_deps)
    endif()

    # Build test binaries/modules, then run CTest (no CTestCustom pre-test scripts).
    if(NOT TARGET adsk_ar_run_tests)
        if(ADSK_AR_MULTI_CONFIG)
            add_custom_target(adsk_ar_run_tests
                COMMAND "${CMAKE_CTEST_COMMAND}" -C "$<CONFIG>" ${CMAKE_CTEST_ARGUMENTS}
                DEPENDS adsk_ar_test_deps
                USES_TERMINAL
                COMMENT "Build test prerequisites and run CTest"
            )
        else()
            add_custom_target(adsk_ar_run_tests
                COMMAND "${CMAKE_CTEST_COMMAND}" ${CMAKE_CTEST_ARGUMENTS}
                DEPENDS adsk_ar_test_deps
                USES_TERMINAL
                COMMENT "Build test prerequisites and run CTest"
            )
        endif()
    endif()
endfunction()

function(register_test test_target)
    cmake_parse_arguments(_arg "" "" "ENV" ${ARGN})

    add_test(NAME ${test_target} COMMAND $<TARGET_FILE:${test_target}>)
    set_tests_properties(${test_target} PROPERTIES WORKING_DIRECTORY "${CMAKE_BINARY_DIR}")
    _adsk_ar_apply_test_environment(${test_target} ENV ${_arg_ENV})

    adsk_ar_add_ctest_run_dependencies(${test_target})
endfunction()

function(register_python_unittests test_name discover_dir)
    cmake_parse_arguments(_arg "" "" "ENV;DEPENDS;BUILD_DEPENDS" ${ARGN})

    _adsk_ar_get_python_executable(_python_exe)
    if(NOT _python_exe)
        message(STATUS "Skipping ${test_name}: no Python interpreter found")
        return()
    endif()

    add_test(
        NAME ${test_name}
        COMMAND "${_python_exe}" -m unittest discover -v -s "${discover_dir}"
    )
    set_tests_properties(${test_name} PROPERTIES WORKING_DIRECTORY "${CMAKE_BINARY_DIR}")
    if(_arg_DEPENDS)
        set_tests_properties(${test_name} PROPERTIES DEPENDS "${_arg_DEPENDS}")
    endif()
    _adsk_ar_apply_test_environment(${test_name} ENV ${_arg_ENV})

    set(_run_tests_build_deps ${_arg_BUILD_DEPENDS})
    if(_arg_DEPENDS)
        list(APPEND _run_tests_build_deps ${_arg_DEPENDS})
    endif()
    adsk_ar_add_ctest_run_dependencies(${_run_tests_build_deps})
endfunction()
