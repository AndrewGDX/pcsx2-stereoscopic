cmake_minimum_required(VERSION 3.22)
project(stereoscopy_policy_tests LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
enable_testing()
find_package(Threads REQUIRED)
get_filename_component(ARMSX2_ROOT "../.." ABSOLUTE)
add_subdirectory("${ARMSX2_ROOT}/3rdparty/googletest" googletest EXCLUDE_FROM_ALL)
add_executable(stereoscopy_policy_tests
    ../ctest/core/GS/stereoscopy_projection_tests.cpp
    ../ctest/core/GS/stereoscopy_shadow_tests.cpp
    packed_stereo_tests.cpp
    displayxr_policy_tests.cpp)
target_include_directories(stereoscopy_policy_tests PRIVATE "${ARMSX2_ROOT}/pcsx2")
target_link_libraries(stereoscopy_policy_tests PRIVATE gtest)
add_test(NAME stereoscopy_policy_tests COMMAND stereoscopy_policy_tests)
