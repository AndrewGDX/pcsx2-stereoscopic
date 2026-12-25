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
    displayxr_policy_tests.cpp
    meta_stereo_policy_tests.cpp
    displayxr_submission_tests.cpp)
target_include_directories(stereoscopy_policy_tests PRIVATE "${ARMSX2_ROOT}/pcsx2"
    "${ARMSX2_ROOT}/platforms/android/app/src/main/cpp"
    "${ARMSX2_ROOT}/platforms/android/app/src/main/cpp/displayxr")
target_link_libraries(stereoscopy_policy_tests PRIVATE gtest)
add_test(NAME stereoscopy_policy_tests COMMAND stereoscopy_policy_tests)

# Compile against both bundled APIs: desktop-only tests cannot catch Android's
# older AddRect(flags, thickness) signature. Use the bundled font loader for headless frames.
foreach(api IN ITEMS android desktop)
    if(api STREQUAL "android")
        set(imgui_dir "${ARMSX2_ROOT}/platforms/android/app/src/main/cpp/3rdparty/imgui")
    else()
        set(imgui_dir "${ARMSX2_ROOT}/3rdparty/imgui")
    endif()
    add_executable(stereo_overlay_${api}_tests
        overlay_drawing_tests.cpp
        "${imgui_dir}/src/imgui.cpp"
        "${imgui_dir}/src/imgui_draw.cpp"
        "${imgui_dir}/src/imgui_tables.cpp"
        "${imgui_dir}/src/imgui_widgets.cpp")
    target_include_directories(stereo_overlay_${api}_tests PRIVATE
        "${ARMSX2_ROOT}/pcsx2" "${imgui_dir}/include" "${imgui_dir}/src")
    target_compile_definitions(stereo_overlay_${api}_tests PRIVATE IMGUI_ENABLE_STB_TRUETYPE)
    target_link_libraries(stereo_overlay_${api}_tests PRIVATE gtest)
    # Assertions reproduce the shipped debug APK's immediate overlay abort.
    if(NOT MSVC)
        target_compile_options(stereo_overlay_${api}_tests PRIVATE -UNDEBUG)
    endif()
    add_test(NAME stereo_overlay_${api}_tests COMMAND stereo_overlay_${api}_tests)
endforeach()

find_package(Python3 COMPONENTS Interpreter REQUIRED)
add_test(NAME stereoscopy_ui_coverage
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/test_ui_coverage.py")
