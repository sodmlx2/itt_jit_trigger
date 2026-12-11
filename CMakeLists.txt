cmake_minimum_required(VERSION 3.16)

project(itt_jit_trigger LANGUAGES C CXX)

message(STATUS "CMake generator: ${CMAKE_GENERATOR}")
message(STATUS "C compiler: ${CMAKE_C_COMPILER_ID} (${CMAKE_C_COMPILER})")
message(STATUS "C++ compiler: ${CMAKE_CXX_COMPILER_ID} (${CMAKE_CXX_COMPILER})")

# Set C/C++ language standards.
set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)

# variables to locate OpenCV and ITTNotify sources.
# These can be set via environment variables or CMake cache variables.
set(OPENCV_SOURCE_DIR "" CACHE PATH "Path to an OpenCV source checkout")
set(ITTNOTIFY_SOURCE_DIR "" CACHE PATH "Path to OpenCV's 3rdparty/ittnotify/src/ittnotify")

# Find OpenCV core library via CMake config files.
if(NOT OpenCV_DIR AND DEFINED ENV{OpenCV_DIR})
    set(OpenCV_DIR "$ENV{OpenCV_DIR}")
endif()

# Find OpenCV source directory via environment variable or relative path.
if(NOT OPENCV_SOURCE_DIR AND DEFINED ENV{OPENCV_SOURCE_DIR})
    set(OPENCV_SOURCE_DIR "$ENV{OPENCV_SOURCE_DIR}")
endif()

# Find ITTNotify source directory via environment variable or relative path.
if(NOT ITTNOTIFY_SOURCE_DIR AND DEFINED ENV{ITTNOTIFY_SOURCE_DIR})
    set(ITTNOTIFY_SOURCE_DIR "$ENV{ITTNOTIFY_SOURCE_DIR}")
endif()

# Find OpenCV source directory via relative path.
if(NOT OPENCV_SOURCE_DIR)
    foreach(_opencv_source_candidate
        "${CMAKE_CURRENT_SOURCE_DIR}/../opencv"
        "${CMAKE_CURRENT_SOURCE_DIR}/../source/repos/opencv"
    )
        if(EXISTS "${_opencv_source_candidate}/CMakeLists.txt")
            get_filename_component(OPENCV_SOURCE_DIR "${_opencv_source_candidate}" ABSOLUTE)
            break()
        endif()
    endforeach()
endif()

# Find OpenCVConfig.cmake via relative path.
if(NOT OpenCV_DIR)
    foreach(_opencv_config_candidate
        "${OPENCV_SOURCE_DIR}/build"
        "${CMAKE_CURRENT_SOURCE_DIR}/build/opencv-core"
    )
        if(EXISTS "${_opencv_config_candidate}/OpenCVConfig.cmake")
            set(OpenCV_DIR "${_opencv_config_candidate}")
            break()
        endif()
    endforeach()
endif()

# Find OpenCV core library via VCPKG.
find_package(OpenCV CONFIG QUIET COMPONENTS core)

# Find OpenCV core library via CMake config files.
if(NOT OpenCV_FOUND)
    message(FATAL_ERROR
        "OpenCV core was not found. Build/install OpenCV core separately, then set "
        "OpenCV_DIR to the directory containing OpenCVConfig.cmake.")
endif()

if(TARGET opencv_core)
    set(OPENCV_CORE_TARGET opencv_core)
else()
    set(OPENCV_CORE_TARGET ${OpenCV_LIBS})
endif()

if(NOT ITTNOTIFY_SOURCE_DIR AND OPENCV_SOURCE_DIR)
    set(ITTNOTIFY_SOURCE_DIR "${OPENCV_SOURCE_DIR}/3rdparty/ittnotify/src/ittnotify")
endif()

if(NOT EXISTS "${ITTNOTIFY_SOURCE_DIR}/jitprofiling.c"
   OR NOT EXISTS "${ITTNOTIFY_SOURCE_DIR}/ittnotify_config.h")
    message(FATAL_ERROR
        "ITT JIT profiling sources were not found. Set ITTNOTIFY_SOURCE_DIR "
        "to OpenCV's 3rdparty/ittnotify/src/ittnotify directory.")
endif()

add_library(itt_jitprofiling STATIC
    "${ITTNOTIFY_SOURCE_DIR}/jitprofiling.c"
)
target_include_directories(itt_jitprofiling
    PUBLIC "${ITTNOTIFY_SOURCE_DIR}/../../include"
    PRIVATE "${ITTNOTIFY_SOURCE_DIR}"
)
if(CMAKE_DL_LIBS)
    target_link_libraries(itt_jitprofiling PUBLIC ${CMAKE_DL_LIBS})
endif()

add_library(poc_dll SHARED examples/poc/poc_dll.c)
set_target_properties(poc_dll PROPERTIES PREFIX "")

add_executable(main
    src/main.cpp
    examples/jit/jit_example.cpp
    examples/poc/poc_example.cpp
    examples/profile/profile_example.cpp
    examples/cv_trace/cv_trace_example.cpp
)

add_dependencies(main poc_dll)
if(CMAKE_SIZEOF_VOID_P EQUAL 8)
    set(ITT_ARCH_BITS 64)
else()
    set(ITT_ARCH_BITS 32)
endif()
target_compile_definitions(main PRIVATE ITT_ARCH_BITS=${ITT_ARCH_BITS})
target_link_libraries(main PRIVATE
    ${OPENCV_CORE_TARGET}
    itt_jitprofiling
)
if(OpenCV_INCLUDE_DIRS)
    target_include_directories(main PRIVATE ${OpenCV_INCLUDE_DIRS})
endif()

foreach(target main poc_dll)
    set_target_properties(${target} PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
        RUNTIME_OUTPUT_DIRECTORY_DEBUG "${CMAKE_BINARY_DIR}/bin"
        RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}/bin"
        RUNTIME_OUTPUT_DIRECTORY_RELWITHDEBINFO "${CMAKE_BINARY_DIR}/bin"
        RUNTIME_OUTPUT_DIRECTORY_MINSIZEREL "${CMAKE_BINARY_DIR}/bin"
    )
endforeach()

set_target_properties(main PROPERTIES
    VS_DEBUGGER_WORKING_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
    VS_DEBUGGER_ENVIRONMENT "INTEL_JIT_PROFILER${ITT_ARCH_BITS}=$<TARGET_FILE:poc_dll>"
)

if(TARGET opencv_core)
    get_target_property(OPENCV_CORE_TYPE opencv_core TYPE)
else()
    set(OPENCV_CORE_TYPE "")
endif()
if(OPENCV_CORE_TYPE STREQUAL "SHARED_LIBRARY")
    add_custom_command(TARGET main POST_BUILD
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different
            "$<TARGET_FILE:${OPENCV_CORE_TARGET}>"
            "$<TARGET_FILE_DIR:main>"
        COMMENT "Copying OpenCV core runtime next to main"
    )
endif()
