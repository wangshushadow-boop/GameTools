cmake_minimum_required(VERSION 3.20)

# 单独运行，避免 build.cmake 执行 CTest 时递归构建。只写入隔离的测试目录。
get_filename_component(repo "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
string(RANDOM LENGTH 10 id)
set(work "${repo}/build/regression-${id}")
unset(ENV{DESTDIR})
file(COPY "${repo}/CMakeLists.txt" "${repo}/build.cmake" "${repo}/cmake"
          "${repo}/modules" "${repo}/tests" "${repo}/examples" "${repo}/third_party" DESTINATION "${work}")

function(run)
    execute_process(COMMAND "${CMAKE_COMMAND}" ${ARGV}
        WORKING_DIRECTORY "${work}" COMMAND_ERROR_IS_FATAL ANY)
endfunction()

# 第一次走普通构建，第二次只改环境参数，数学和建造规则仍应拒绝非有限输入。
if(CMAKE_HOST_WIN32)
    set(fast "/fp:fast")
else()
    set(fast "-ffast-math")
endif()
set(ENV{CXXFLAGS} "-DGAMETOOLS_TEST_FIRST")
run(-P build.cmake)
set(math "${work}/modules/math/include/gametools/math")
file(WRITE "${math}/old.hpp" "// old")
file(WRITE "${math}/edited.hpp" "// original")
set(ENV{CXXFLAGS} "-DGAMETOOLS_TEST_SECOND ${fast}")
run(-P build.cmake)
file(GLOB_RECURSE caches "${work}/build/CMakeCache.txt")
list(LENGTH caches count)
if(NOT count EQUAL 2)
    message(FATAL_ERROR "CXXFLAGS 改变后没有隔离构建缓存")
endif()
foreach(cache IN LISTS caches)
    file(STRINGS "${cache}" flags REGEX "^CMAKE_CXX_FLAGS:STRING=.*GAMETOOLS_TEST_SECOND")
    if(flags)
        get_filename_component(full "${cache}" DIRECTORY)
    endif()
endforeach()
if(NOT full)
    message(FATAL_ERROR "未使用第二次传入的 CXXFLAGS")
endif()

# 模拟不同构建目录共用同一个 --prefix，并保留同目录的其他文件。
set(prefix "${work}/shared prefix")
run(--install "${full}" --config Release --prefix "${prefix}")
# 模拟版本升级、上次未安装的同名文件和用户修改过的文件。
set(headers "${prefix}/include/gametools/math")
file(RENAME "${math}/old.hpp" "${math}/new.hpp")
file(WRITE "${headers}/new.hpp" "keep")
file(WRITE "${headers}/edited.hpp" "keep")
file(WRITE "${prefix}/lib/keep.txt" "keep")
unset(ENV{CXXFLAGS})
include("${repo}/cmake/Modules.cmake")
# 先停用数学模块，否则重装会覆盖上面模拟的用户改动。
list(REMOVE_ITEM gametools_modules Math)
list(PREPEND gametools_modules Math)
foreach(disabled IN LISTS gametools_modules)
    string(TOUPPER "${disabled}" key)
    set(build "${work}/${disabled}-off")
    run(-S . -B "${build}" -DCMAKE_BUILD_TYPE=Debug -DCMAKE_DEBUG_POSTFIX=_d -DBUILD_TESTING=OFF
        "-DGAMETOOLS_BUILD_${key}=OFF")
    # 限制同时写出的调试符号文件数，避免大量小目标争用 MSVC PDB 服务。
    run(--build "${build}" --config Debug --parallel 4)
    # 让新旧归档使用相同时间戳，复现安装程序误判为无需更新的情况。
    file(GLOB_RECURSE archives "${build}/*GameTools_d.a" "${build}/*GameTools_d.lib")
    list(GET archives 0 archive)
    get_filename_component(name "${archive}" NAME)
    file(TOUCH_NOCREATE "${archive}" "${prefix}/lib/${name}")
    run(--install "${build}" --config Debug --prefix "${prefix}")
    file(GLOB leftover "${prefix}/lib/*GameTools${disabled}.*" "${prefix}/lib/*GameTools${disabled}_d.*")
    string(TOLOWER "${disabled}" folder)
    file(GLOB_RECURSE leftover_headers "${prefix}/include/gametools/${folder}/*.hpp")
    if(disabled STREQUAL "Math")
        if(NOT EXISTS "${headers}/new.hpp" OR NOT EXISTS "${headers}/edited.hpp")
            message(FATAL_ERROR "清理历史头文件时未能区分旧文件与用户文件")
        endif()
        list(REMOVE_ITEM leftover_headers "${headers}/new.hpp" "${headers}/edited.hpp")
    endif()
    if(leftover OR leftover_headers OR NOT EXISTS "${prefix}/lib/keep.txt")
        message(FATAL_ERROR "切换模块时清理范围错误：${disabled}")
    endif()

    # 比较真实归档，防止安装只更新头文件或导出目标，聚合库仍为上个版本。
    run(-E compare_files "${archive}" "${prefix}/lib/${name}")
    run(-S examples -B "${build}/consumer" -DCMAKE_BUILD_TYPE=Debug
        "-DGameTools_DIR=${prefix}/lib/cmake/GameTools")
    run(--build "${build}/consumer" --config Debug --parallel 4)
    execute_process(COMMAND "${CMAKE_CTEST_COMMAND}" --test-dir "${build}/consumer"
        -C Debug --output-on-failure --no-tests=error COMMAND_ERROR_IS_FATAL ANY)
endforeach()
file(REMOVE_RECURSE "${work}")
message(STATUS "构建缓存、快速浮点和共用安装目录回归通过")
