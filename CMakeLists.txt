cmake_minimum_required(VERSION 3.20.0)

project(Garmin VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
# sources include headers relative to their tool's folder, e.g. "helpers/bytes.h"
set(CMAKE_INCLUDE_CURRENT_DIR ON)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE RelWithDebInfo CACHE STRING "Debug Release RelWithDebInfo MinSizeRel" FORCE)
endif()

set(EXECUTABLE_OUTPUT_PATH ${PROJECT_BINARY_DIR}/bin)
set(LIBRARY_OUTPUT_PATH ${PROJECT_BINARY_DIR}/bin)

find_package(PROJ REQUIRED)
find_package(GDAL REQUIRED)
find_package(Iconv REQUIRED)

add_subdirectory(srcCommon)
add_subdirectory(srcDecodeImg)
add_subdirectory(srcEncodeImg)

# conformance tests: encode synthetic rasters, check the IMG against RASTER_IMG.md (needs Python 3 with GDAL, numpy)
enable_testing()
find_package(Python3 COMPONENTS Interpreter)
if(Python3_FOUND)
    add_test(NAME conformance COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_SOURCE_DIR}/tests/conformance/test_format.py)
    set_tests_properties(conformance PROPERTIES ENVIRONMENT "ENCODEIMG=$<TARGET_FILE:encodeimg>")
endif()
