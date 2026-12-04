cmake_minimum_required (VERSION 3.26)

if(NOT AR_SAMPLES_DIR)
    set(AR_SAMPLES_DIR "samples")
endif()

set(ADSK_AR_MYPYTHONRESOLVERDATASET_TARGET MyPythonResolverDataSet)

source_group(TREE ${CMAKE_CURRENT_SOURCE_DIR}
			 PREFIX "Source Files"
			 FILES 
				${CMAKE_CURRENT_SOURCE_DIR}/plugInfo.json
				${CMAKE_CURRENT_SOURCE_DIR}/MyPythonResolverDataSet.py)

install (
	FILES
		${CMAKE_CURRENT_SOURCE_DIR}/plugInfo.json
		${CMAKE_CURRENT_SOURCE_DIR}/MyPythonResolverDataSet.py
	DESTINATION ${AR_SAMPLES_DIR}/${ADSK_AR_MYPYTHONRESOLVERDATASET_TARGET}
)