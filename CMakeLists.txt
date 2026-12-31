cmake_minimum_required(VERSION 3.20)
project(GameTools LANGUAGES CXX)

include(cmake/Modules.cmake)

# 新目录保留源文件时间，便于示例增量编译。覆盖安装时防止同时间戳的旧归档残留。
install(CODE [[
    list(LENGTH CMAKE_INSTALL_MANIFEST_FILES _gametools_first_file)
    set(_gametools_saved_install_always "$ENV{CMAKE_INSTALL_ALWAYS}")
    if(EXISTS "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}")
        set(ENV{CMAKE_INSTALL_ALWAYS} 1)
    endif()
]])

if(MSVC)
    add_compile_options(/utf-8)
endif()

# 聚合库保留原有的单文件链接方式，便于 Unreal 等非 CMake 调用方使用。
add_library(GameTools STATIC)
add_library(GameTools::GameTools ALIAS GameTools)
target_compile_features(GameTools PUBLIC cxx_std_20)
install(TARGETS GameTools EXPORT GameToolsTargets ARCHIVE DESTINATION lib)

foreach(name IN LISTS gametools_enabled)
    string(TOLOWER "${name}" folder)
    set(target GameTools${name})
    set(headers "${CMAKE_CURRENT_SOURCE_DIR}/modules/${folder}/include")
    list(TRANSFORM gametools_${name}_sources PREPEND "modules/${folder}/src/" OUTPUT_VARIABLE sources)

    # 每份实现只编译一次。单模块库和聚合库都包含实际目标文件。
    add_library(${target}Objects OBJECT ${sources})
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
endforeach()

# 共享向量和旋转只供实现使用，独立安装仍无需 Math 归档和头文件。
foreach(name Building Planet Terrain)
    if(TARGET GameTools${name}Objects)
        target_include_directories(GameTools${name}Objects PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/modules/math/include")
    endif()
endforeach()

# 只让实现文件使用受检运算，不让使用者依赖第三方头文件。
foreach(name Crafting Attributes Economy Loot)
    if(TARGET GameTools${name}Objects)
        target_include_directories(GameTools${name}Objects SYSTEM PRIVATE
            "${CMAKE_CURRENT_SOURCE_DIR}/third_party/safeint")
    endif()
endforeach()
install(FILES third_party/safeint/LICENSE DESTINATION share/GameTools/licenses RENAME SafeInt.txt)

# 只约束实际执行数学运算的编译单元，不改变调用方和其他模块的优化选项。
function(gametools_precise_math target)
    if(precise_math_option)
        target_compile_options(${target} PRIVATE ${precise_math_option})
    endif()
endfunction()
if(MSVC)
    set(precise_math_option /fp:precise)
elseif(CMAKE_CXX_COMPILER_ID MATCHES "^(GNU|Clang|AppleClang|IntelLLVM)$")
    set(precise_math_option -fno-fast-math)
endif()
if(TARGET GameToolsDestructionObjects AND precise_math_option)
    set_property(SOURCE modules/destruction/src/footprint.cpp APPEND PROPERTY COMPILE_OPTIONS ${precise_math_option})
endif()
if(TARGET GameToolsVoxelObjects AND precise_math_option)
    set_property(SOURCE modules/voxel/src/demand.cpp APPEND PROPERTY COMPILE_OPTIONS ${precise_math_option})
endif()
if(TARGET GameToolsActionObjects AND precise_math_option)
    set_property(SOURCE modules/action/src/interaction.cpp APPEND PROPERTY COMPILE_OPTIONS ${precise_math_option})
endif()
foreach(name IN ITEMS Math Building Planet Terrain)
    if(TARGET GameTools${name}Objects)
        gametools_precise_math(GameTools${name}Objects)
    endif()
endforeach()

set(package_dir lib/cmake/GameTools)
install(EXPORT GameToolsTargets NAMESPACE GameTools:: DESTINATION ${package_dir})
install(FILES cmake/GameToolsConfig.cmake DESTINATION ${package_dir})
install(SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/cmake/PruneModules.cmake")
install(CODE [[
    unset(_gametools_first_file)
    set(ENV{CMAKE_INSTALL_ALWAYS} "${_gametools_saved_install_always}")
    unset(_gametools_saved_install_always)
]])

if(CMAKE_SOURCE_DIR STREQUAL PROJECT_SOURCE_DIR)
    include(CTest)
    if(BUILD_TESTING)
        add_subdirectory(tests)
    endif()
endif()
