cmake_minimum_required(VERSION 3.20)
project(GameTools LANGUAGES CXX)

include(cmake/Modules.cmake)

if(MSVC)
    add_compile_options(/utf-8)
endif()

# 聚合库保留原有的单文件链接方式，便于 Unreal 等非 CMake 调用方使用。
add_library(GameTools STATIC)
add_library(GameTools::GameTools ALIAS GameTools)
target_compile_features(GameTools PUBLIC cxx_std_20)
install(TARGETS GameTools EXPORT GameToolsTargets ARCHIVE DESTINATION lib)

function(gametools_module name)
    if(NOT name IN_LIST gametools_enabled)
        return()
    endif()
    string(TOLOWER "${name}" folder)
    set(target GameTools${name})
    set(headers "${CMAKE_CURRENT_SOURCE_DIR}/modules/${folder}/include")

    # 每份实现只编译一次。单模块库和聚合库都包含实际目标文件。
    add_library(${target}Objects OBJECT ${ARGN})
    target_compile_features(${target}Objects PRIVATE cxx_std_20)
    target_include_directories(${target}Objects PRIVATE "${headers}")
    set_target_properties(${target}Objects PROPERTIES POSITION_INDEPENDENT_CODE ON CXX_EXTENSIONS OFF)

    add_library(${target} STATIC)
    add_library(GameTools::${name} ALIAS ${target})
    set_target_properties(${target} PROPERTIES EXPORT_NAME ${name})
    target_compile_features(${target} PUBLIC cxx_std_20)
    foreach(library IN ITEMS ${target} GameTools)
        target_sources(${library} PRIVATE $<TARGET_OBJECTS:${target}Objects>)
        target_include_directories(${library} INTERFACE
            "$<BUILD_INTERFACE:${headers}>" "$<INSTALL_INTERFACE:include>")
    endforeach()

    install(TARGETS ${target} EXPORT GameToolsTargets ARCHIVE DESTINATION lib)
    install(DIRECTORY "${headers}/" DESTINATION include)
endfunction()

gametools_module(Inventory modules/inventory/src/transfer.cpp)
gametools_module(Math modules/math/src/space.cpp)

set(package_dir lib/cmake/GameTools)
install(EXPORT GameToolsTargets NAMESPACE GameTools:: DESTINATION ${package_dir})
install(FILES cmake/GameToolsConfig.cmake DESTINATION ${package_dir})

if(CMAKE_SOURCE_DIR STREQUAL PROJECT_SOURCE_DIR)
    include(CTest)
    if(BUILD_TESTING)
        add_subdirectory(tests)
    endif()
endif()
