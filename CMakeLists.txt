# CMakeLists.txt : Top-level CMake project file, do global configuration
# and include sub-projects here.
#
cmake_minimum_required(VERSION 3.16)

project(SoftwareRenderer LANGUAGES C CXX)

set(CMAKE_CXX_EXTENSIONS OFF)

option(SR_BUILD_EXAMPLES "Build SoftwareRenderer example applications" ON)
option(SR_BUILD_TESTS "Build SoftwareRenderer unit tests" OFF)

# Include sub-projects.
add_subdirectory(extern)
add_subdirectory(src)

if(SR_BUILD_EXAMPLES)
	add_subdirectory(examples)
endif()

if(SR_BUILD_TESTS)
	enable_testing()
	add_subdirectory(tests)
endif()