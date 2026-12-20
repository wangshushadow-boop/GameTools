cmake_minimum_required(VERSION 3.20)

if(NOT DEFINED CONFIG)
    set(CONFIG Release)
endif()
if(NOT CONFIG MATCHES "^(Debug|Release|RelWithDebInfo|MinSizeRel)$")
    message(FATAL_ERROR "CONFIG 请选择 Debug、Release、RelWithDebInfo 或 MinSizeRel")
endif()

# 默认安装路径保持不变。子集单独构建和安装，避免残留其他模块的头文件或库。
include("${CMAKE_CURRENT_LIST_DIR}/cmake/Modules.cmake")
# 组件增加后，调用方仍可用短命令选择所需集合，构建目录按清单顺序生成。
if(DEFINED ONLY)
    string(REPLACE "," ";" selected "${ONLY}")
    if(NOT selected)
        message(FATAL_ERROR "ONLY 至少需要一个组件名")
    endif()
    foreach(name IN LISTS selected)
        if(NOT name IN_LIST gametools_modules)
            message(FATAL_ERROR "未知组件 ${name}，可选组件为 ${gametools_modules}")
        endif()
    endforeach()
    set(gametools_enabled "")
    foreach(module IN LISTS gametools_modules)
        string(TOUPPER "${module}" key)
        if(module IN_LIST selected)
            list(APPEND gametools_enabled "${module}")
            set(GAMETOOLS_BUILD_${key} ON)
        else()
            set(GAMETOOLS_BUILD_${key} OFF)
        endif()
    endforeach()
endif()
set(subset "")
if(NOT gametools_enabled STREQUAL gametools_modules)
    list(JOIN gametools_enabled "-" selected)
    string(TOLOWER "/${selected}-only" subset)
endif()

set(platform "${CMAKE_HOST_SYSTEM_NAME}")
if(CMAKE_HOST_WIN32)
    set(platform Win64)
endif()

# 让 CMake 选择默认编译器和生成器。显式指定时按选择隔离缓存。
set(options -DBUILD_TESTING=ON "-DCMAKE_BUILD_TYPE=${CONFIG}")
foreach(module IN LISTS gametools_modules)
    string(TOUPPER "${module}" key)
    list(APPEND options "-DGAMETOOLS_BUILD_${key}=${GAMETOOLS_BUILD_${key}}")
endforeach()
foreach(name IN ITEMS CMAKE_CXX_COMPILER CMAKE_TOOLCHAIN_FILE CMAKE_CXX_FLAGS CMAKE_EXE_LINKER_FLAGS)
    if(DEFINED ${name})
        list(APPEND options "-D${name}=${${name}}")
    endif()
endforeach()

set(cache_key "${CMAKE_COMMAND}|${options}|$ENV{CXX}|$ENV{CMAKE_TOOLCHAIN_FILE}")
# CMake 只在初始化缓存时读取这些环境变量。切换参数时也要切换构建目录。
foreach(name IN ITEMS CXXFLAGS LDFLAGS CL _CL_)
    string(APPEND cache_key "|${name}=$ENV{${name}}")
endforeach()
foreach(name IN ITEMS CMAKE_GENERATOR CMAKE_GENERATOR_PLATFORM CMAKE_GENERATOR_TOOLSET)
    if(DEFINED ${name})
        set(ENV{${name}} "${${name}}")
    endif()
    string(APPEND cache_key "|$ENV{${name}}")
endforeach()
string(SHA256 cache_id "${cache_key}")
string(SUBSTRING "${cache_id}" 0 12 cache_id)

set(root "${CMAKE_CURRENT_LIST_DIR}")
# 模块开关已包含在缓存键内。Windows 的 MSBuild 跟踪文件路径会超长，缓存无需再拼接整份模块名。
set(build_dir "${root}/build/${platform}/${cache_id}/${CONFIG}")
set(prefix "${root}/out/${platform}${subset}/${CONFIG}")

execute_process(
    COMMAND "${CMAKE_COMMAND}" -S "${root}" -B "${build_dir}" ${options}
    COMMAND_ERROR_IS_FATAL ANY)
execute_process(
    COMMAND "${CMAKE_COMMAND}" --build "${build_dir}" --config "${CONFIG}" --parallel
    COMMAND_ERROR_IS_FATAL ANY)
execute_process(
    COMMAND "${CMAKE_CTEST_COMMAND}" --test-dir "${build_dir}" -C "${CONFIG}"
            --output-on-failure --no-tests=error
    COMMAND_ERROR_IS_FATAL ANY)
execute_process(
    COMMAND "${CMAKE_COMMAND}" --install "${build_dir}" --config "${CONFIG}" --prefix "${prefix}"
    COMMAND_ERROR_IS_FATAL ANY)
