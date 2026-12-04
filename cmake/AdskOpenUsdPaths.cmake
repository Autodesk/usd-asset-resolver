# OpenUSD pxr Python module search paths under an install prefix.
#
# OpenUSD 26.08+ (default install): site-packages under the prefix
#   Windows:  <prefix>/Lib/site-packages
#   Unix:     <prefix>/lib/pythonX.Y/site-packages
# Older / custom (PXR_PYTHON_INSTALL_DIR=lib/python):
#   <prefix>/lib/python, and on some Windows builds <prefix>/bin/python

function(adsk_ar_get_openusd_python_path_dirs usd_prefix out_var)
    set(_dirs "")
    if(NOT usd_prefix OR NOT IS_DIRECTORY "${usd_prefix}")
        set(${out_var} "" PARENT_SCOPE)
        return()
    endif()

    if(WIN32)
        set(_site_packages "${usd_prefix}/Lib/site-packages")
        if(IS_DIRECTORY "${_site_packages}")
            list(APPEND _dirs "${_site_packages}")
        endif()
    else()
        if(DEFINED Python3_VERSION_MAJOR AND DEFINED Python3_VERSION_MINOR)
            set(_versioned_sp
                "${usd_prefix}/lib/python${Python3_VERSION_MAJOR}.${Python3_VERSION_MINOR}/site-packages")
            if(IS_DIRECTORY "${_versioned_sp}")
                list(APPEND _dirs "${_versioned_sp}")
            endif()
        endif()
        file(GLOB _site_pkg_candidates LIST_DIRECTORIES true
            "${usd_prefix}/lib/python*/site-packages")
        foreach(_candidate IN LISTS _site_pkg_candidates)
            if(IS_DIRECTORY "${_candidate}")
                list(APPEND _dirs "${_candidate}")
            endif()
        endforeach()
    endif()

    foreach(_legacy_rel IN ITEMS lib/python bin/python)
        set(_legacy_path "${usd_prefix}/${_legacy_rel}")
        if(IS_DIRECTORY "${_legacy_path}")
            list(APPEND _dirs "${_legacy_path}")
        endif()
    endforeach()

    if(_dirs)
        list(REMOVE_DUPLICATES _dirs)
    endif()
    set(${out_var} ${_dirs} PARENT_SCOPE)
endfunction()
