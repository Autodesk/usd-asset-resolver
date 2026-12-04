set(ADSK_AR_EXTENSIONS_SANDBOX "AdskUsdAssetResolverExtensionsSandbox")

add_executable(${ADSK_AR_EXTENSIONS_SANDBOX}
    launcher_main.cpp
    SettingsSandbox.cpp
    PathViewerSandbox.cpp
)
target_link_libraries(${ADSK_AR_EXTENSIONS_SANDBOX} PRIVATE
    ${ADSK_AR_EXTENSIONS_LIBNAME}
    Qt6::Widgets Qt6::Core Qt6::Gui
    usd Python3::Python
    AdskUsdAssetResolver
)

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
get_filename_component(Qt6_BIN_DIR "${_qt_core_loc}" DIRECTORY)
get_filename_component(Qt6_ROOT "${Qt6_BIN_DIR}/.." ABSOLUTE)
set(QT_PLUGIN_DIR "${Qt6_ROOT}/plugins")
if(APPLE)
    set(_qt_search "${_qt_core_loc}")
    foreach(_unused RANGE 8)
        if(EXISTS "${_qt_search}/QtWidgets.framework")
            foreach(_plugins_candidate
                    "${_qt_search}/plugins"
                    "${_qt_search}/../plugins")
                get_filename_component(_plugins_candidate "${_plugins_candidate}" ABSOLUTE)
                if(EXISTS "${_plugins_candidate}/platforms")
                    set(QT_PLUGIN_DIR "${_plugins_candidate}")
                    break()
                endif()
            endforeach()
            break()
        endif()
        get_filename_component(_qt_parent "${_qt_search}" DIRECTORY)
        if(_qt_parent STREQUAL _qt_search)
            break()
        endif()
        set(_qt_search "${_qt_parent}")
    endforeach()
endif()

target_compile_definitions(${ADSK_AR_EXTENSIONS_SANDBOX} PRIVATE
    SANDBOX_QT_PLUGIN_PATH="${QT_PLUGIN_DIR}"
)
target_compile_definitions(${ADSK_AR_EXTENSIONS_SANDBOX} PRIVATE QT_NO_KEYWORDS)

if(WIN32)
    set(_vs_debug_extra "")
    list(APPEND _vs_debug_extra "QT_QPA_PLATFORM_PLUGIN_PATH=${QT_PLUGIN_DIR}/platforms")
    if(COMMAND adsk_ar_get_vs_debugger_env)
        adsk_ar_get_vs_debugger_env(_vs_debug_env EXTRA ${_vs_debug_extra})
        string(REGEX REPLACE "^PATH=" "PATH=${Qt6_BIN_DIR};" _vs_debug_env "${_vs_debug_env}")
    else()
        set(_vs_debug_env "PATH=${Qt6_BIN_DIR};${CMAKE_BINARY_DIR}/bin;$(PATH)\nPXR_PLUGINPATH_NAME=${CMAKE_BINARY_DIR}/bin\n${_vs_debug_extra}")
    endif()
    set_target_properties(${ADSK_AR_EXTENSIONS_SANDBOX} PROPERTIES
        VS_DEBUGGER_ENVIRONMENT "${_vs_debug_env}"
    )
endif()
