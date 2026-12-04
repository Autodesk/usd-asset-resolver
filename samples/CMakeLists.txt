cmake_minimum_required(VERSION 3.26)

# Relative to CMAKE_INSTALL_PREFIX; override with -DAR_SAMPLES_DIR=... at configure time.
if(NOT AR_SAMPLES_DIR)
    set(AR_SAMPLES_DIR "samples")
endif()

# OpenUSD (pxr) is found by the root CMakeLists.txt before add_subdirectory(samples).
# Standalone sample builds call find_package(pxr) in each sample CMakeLists.txt.

add_subdirectory(MyResolverDataSet)
add_subdirectory(MyPythonResolverDataSet)
add_subdirectory(MyURIResolver)
