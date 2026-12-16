cmake_minimum_required(VERSION 3.20)

if(NOT DEFINED CONFIG)
    set(CONFIG Release)
endif()
if(NOT CONFIG MATCHES "^(Debug|Release|RelWithDebInfo|MinSizeRel)$")
    message(FATAL_ERROR "CONFIG 请选择 Debug、Release、RelWithDebInfo 或 MinSizeRel")
endif()

# 平台分支只决定工具链和配置参数。
if(CMAKE_HOST_WIN32)
    set(msvc "14.44")
    set(platform Win64)
    set(toolchain "MSVC-${msvc}")
    set(options -G "Visual Studio 17 2022" -A x64 -T "v143,version=${msvc}")
elseif(CMAKE_HOST_SYSTEM_NAME STREQUAL "Linux")
    set(clang "20.1.8")
    set(platform Linux)
    set(toolchain "Clang-${clang}")
    if(DEFINED ENV{CXX})
        set(compiler "$ENV{CXX}")
    elseif(DEFINED ENV{LINUX_MULTIARCH_ROOT})
        set(compiler "$ENV{LINUX_MULTIARCH_ROOT}/x86_64-unknown-linux-gnu/bin/clang++")
    else()
        string(REGEX MATCH "^[0-9]+" major "${clang}")
        find_program(compiler NAMES clang++-${major} clang++ REQUIRED)
    endif()
    execute_process(COMMAND "${compiler}" --version OUTPUT_VARIABLE version COMMAND_ERROR_IS_FATAL ANY)
    string(REGEX MATCH "clang version ([0-9.]+)" match "${version}")
    if(NOT CMAKE_MATCH_1 STREQUAL clang)
        message(FATAL_ERROR "请将 CXX 指向 Clang ${clang} 的 clang++，当前编译器为 ${compiler}")
    endif()
    set(options "-DCMAKE_CXX_COMPILER=${compiler}" "-DCMAKE_BUILD_TYPE=${CONFIG}")
else()
    message(FATAL_ERROR "此脚本支持 Windows 和 Linux。其他平台请直接使用 CMake。")
endif()

# 两个平台共用同一套构建步骤。任一步失败都不安装。
set(root "${CMAKE_CURRENT_LIST_DIR}")
set(build_dir "${root}/build/${platform}/${toolchain}/${CONFIG}")
set(prefix "${root}/out/${platform}/${CONFIG}")

execute_process(
    COMMAND "${CMAKE_COMMAND}" -S "${root}" -B "${build_dir}" ${options} -DBUILD_TESTING=ON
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
