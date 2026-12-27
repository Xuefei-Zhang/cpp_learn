cmake_minimum_required(VERSION 3.20)

project(cpp_engineering_mastery_lab LANGUAGES CXX)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

include(cmake/ProjectOptions.cmake)
include(cmake/Warnings.cmake)
include(cmake/Sanitizers.cmake)
include(cmake/Dependencies.cmake)

enable_testing()

include("${Catch2_SOURCE_DIR}/extras/Catch.cmake")

function(cppml_add_test module week)
    add_executable(${module}_test tests/core/${module}.test.cpp)
    target_link_libraries(
        ${module}_test
        PRIVATE
            cppml_project_options
            cppml_warnings
            cppml_sanitizers
            Catch2::Catch2WithMain
    )
    catch_discover_tests(${module}_test TEST_PREFIX "${week}:")
endfunction()

cppml_add_test(span_like week01)
cppml_add_test(scope_guard week02)
cppml_add_test(unique_resource week02)

add_executable(static_vector_bench benchmarks/containers/static_vector_bench.cpp)

target_link_libraries(
    static_vector_bench
    PRIVATE
        cppml_project_options
        cppml_warnings
        cppml_sanitizers
        benchmark::benchmark_main
)
