cmake_minimum_required(VERSION 3.20)
project(GameToolsExample LANGUAGES CXX)
find_package(GameTools CONFIG REQUIRED)
enable_testing()

if(MSVC)
    add_compile_options(/utf-8)
endif()

function(gametools_register_example name source)
    add_executable(${name} "${source}")
    target_link_libraries(${name} PRIVATE ${ARGN})
    add_test(NAME ${name} COMMAND ${name})
endfunction()

include(Examples.cmake)
