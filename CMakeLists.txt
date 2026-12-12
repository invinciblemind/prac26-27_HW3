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

add_executable(ga src/main.cpp)
configure_hw3_target(ga)

add_executable(analyze tools/analyze.cpp)
configure_hw3_target(analyze)

include(CTest)
if(BUILD_TESTING)
    add_executable(life_test tests/life_test.cpp)
    configure_hw3_target(life_test)
    add_test(NAME life_test COMMAND life_test)

    add_executable(ga_test tests/ga_test.cpp)
    configure_hw3_target(ga_test)
    add_test(NAME ga_test COMMAND ga_test)

    # Temporary scaffolding: remove this property when real tests are added.
    set_tests_properties(life_test ga_test PROPERTIES SKIP_RETURN_CODE 77)
endif()
