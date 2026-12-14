cmake_minimum_required(VERSION 3.16)

project(prac26_27_hw3 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

function(configure_hw3_target target)
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/include")
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /utf-8)
    elseif(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endfunction()

add_library(life STATIC src/life.cpp)
configure_hw3_target(life)

add_library(life_fitness STATIC src/life_fitness.cpp)
configure_hw3_target(life_fitness)
target_link_libraries(life_fitness PUBLIC life)

add_library(variant17 STATIC src/variant17.cpp)
configure_hw3_target(variant17)

add_library(ga_core STATIC src/ga.cpp)
configure_hw3_target(ga_core)

add_library(output STATIC src/output.cpp)
configure_hw3_target(output)
target_link_libraries(output PUBLIC life)

add_executable(ga src/main.cpp)
configure_hw3_target(ga)
target_link_libraries(ga PRIVATE ga_core life_fitness variant17 output)

add_executable(analyze tools/analyze.cpp)
configure_hw3_target(analyze)

include(CTest)
if(BUILD_TESTING)
    add_executable(life_test tests/life_test.cpp)
    configure_hw3_target(life_test)
    target_link_libraries(life_test PRIVATE life)
    add_test(NAME life_test COMMAND life_test)

    add_executable(ga_test tests/ga_test.cpp)
    configure_hw3_target(ga_test)
    target_link_libraries(ga_test PRIVATE ga_core life_fitness variant17 output)
    add_test(NAME ga_test COMMAND ga_test)

    # Python is used only for protocol/CLI integration tests, not for the research tools.
    find_package(Python3 COMPONENTS Interpreter QUIET)
    if(Python3_Interpreter_FOUND)
        add_test(NAME pipeline_test
            COMMAND "${Python3_EXECUTABLE}" "${PROJECT_SOURCE_DIR}/tests/pipeline_test.py"
                    "$<TARGET_FILE:analyze>" "${PROJECT_SOURCE_DIR}")
        set_tests_properties(pipeline_test PROPERTIES TIMEOUT 120)
    endif()
endif()
