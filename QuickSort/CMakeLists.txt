cmake_minimum_required(VERSION 3.20)
project(QuickSort LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(FetchContent)
FetchContent_Declare(
    nanobench
    GIT_REPOSITORY https://github.com/martinus/nanobench.git
    GIT_TAG v4.6.0
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(nanobench)

add_executable(QuickSort sort.h main.cpp)
target_link_libraries(QuickSort PRIVATE nanobench)
target_compile_definitions(QuickSort PRIVATE
    QUICKSORT_BENCHMARKS_DIR="${CMAKE_CURRENT_SOURCE_DIR}/benchmarks")
if (MSVC)
    target_compile_options(QuickSort PRIVATE /W4 /Zc:__cplusplus)
else()
    target_compile_options(QuickSort PRIVATE -Wall -Wextra -Wpedantic)
endif()

FetchContent_Declare(
    googletest
    GIT_REPOSITORY https://github.com/google/googletest.git
    GIT_TAG v1.18.0
)
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

enable_testing()
add_executable(quicksort_tests tests.cpp)
target_link_libraries(quicksort_tests PRIVATE GTest::gtest_main)

if (MINGW)
    get_filename_component(mingw_bin "${CMAKE_CXX_COMPILER}" DIRECTORY)
    foreach(sort_target QuickSort quicksort_tests)
        target_link_options(${sort_target} PRIVATE -static-libgcc -static-libstdc++)
        if (EXISTS "${mingw_bin}/libwinpthread-1.dll")
            add_custom_command(TARGET ${sort_target} POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    "${mingw_bin}/libwinpthread-1.dll" "$<TARGET_FILE_DIR:${sort_target}>"
                VERBATIM)
        endif()
    endforeach()
endif()

include(GoogleTest)
gtest_discover_tests(quicksort_tests)
