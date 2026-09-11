cmake_minimum_required(VERSION 3.14)
project(sonde_temperature_tests CXX C)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_C_STANDARD 11)

add_executable(unit_tests
    test_tmp102.cpp
    ${CMAKE_SOURCE_DIR}/../firmware/Core/Src/tmp102.c
    ${CMAKE_SOURCE_DIR}/../firmware/Core/Src/debounce.c
)

target_include_directories(unit_tests PRIVATE
    ${CMAKE_SOURCE_DIR}
    ${CMAKE_SOURCE_DIR}/../firmware/Core/Inc
)

enable_testing()
add_test(NAME unit_tests COMMAND unit_tests)
