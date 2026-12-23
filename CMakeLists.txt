# Tests on the computer for the plain C++ parts of esp-dlna-cam (lib/cam_core). The firmware itself is built with PlatformIO (see README.md).
#   cmake -S . -B build && cmake --build build && ctest --test-dir build --output-on-failure
cmake_minimum_required(VERSION 3.16)
project(esp_dlna_cam_tests CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()
add_compile_options(-Wall -Wextra -Wno-unused-parameter)

file(GLOB CAM_SRC ${CMAKE_SOURCE_DIR}/lib/cam_core/src/*.cpp)
add_library(cam_core STATIC ${CAM_SRC})
target_include_directories(cam_core PUBLIC ${CMAKE_SOURCE_DIR}/lib/cam_core/src)

file(GLOB TEST_SRC ${CMAKE_SOURCE_DIR}/test/*.cpp)
add_executable(unit_tests ${TEST_SRC})
target_link_libraries(unit_tests cam_core)
target_include_directories(unit_tests PRIVATE ${CMAKE_SOURCE_DIR}/test)

enable_testing()
add_test(NAME unit_tests COMMAND unit_tests)
