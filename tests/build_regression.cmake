cmake_minimum_required(VERSION 3.20)

# 单独运行，避免 build.cmake 执行 CTest 时递归构建。只写入隔离的测试目录。
get_filename_component(repo "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
include("${repo}/cmake/Temporary.cmake")
gametools_workspace(gt-test)
unset(ENV{DESTDIR})
file(COPY "${repo}/CMakeLists.txt" "${repo}/build.cmake" "${repo}/cmake"
          "${repo}/modules" "${repo}/tests" "${repo}/examples" "${repo}/third_party" DESTINATION "${work}")

function(run)
    gametools_run("${CMAKE_COMMAND}" ${ARGV} WORKING_DIRECTORY "${work}")
endfunction()

function(fail reason)
    gametools_remove("${cleanup}")
    message(FATAL_ERROR "${reason}")
endfunction()

# 子集和调试构建只做验证。以下探针仅写入隔离副本。
file(WRITE "${work}/build/gt/keep.txt" "keep")
execute_process(COMMAND "${CMAKE_COMMAND}" -DONLY=Math -P build.cmake
    WORKING_DIRECTORY "${work}" RESULT_VARIABLE status OUTPUT_QUIET ERROR_QUIET)
if(status STREQUAL "0" OR NOT EXISTS "${work}/build/gt/keep.txt")
    fail("未保护已有的同名目录")
endif()
file(RENAME "${work}/build/gt" "${work}/unmanaged")
run(-DONLY=Math -DEXAMPLES=ON -P build.cmake)
set(cache "${work}/build/gt")
if(EXISTS "${cache}/package")
    fail("示例验证结束后留下了临时安装包")
endif()
file(GLOB_RECURSE libraries "${cache}/lib/*GameToolsMath.lib" "${cache}/lib/*GameToolsMath.a")
list(GET libraries 0 library)
file(TIMESTAMP "${library}" before "%s")
run(-E sleep 1)
run(-DONLY=Math -DEXAMPLES=ON -P build.cmake)
run(-DONLY=Math,Inventory -P build.cmake)
file(TIMESTAMP "${library}" after "%s")
if(NOT before STREQUAL after)
    fail("重复构建或新增模块时重写了未修改的数学库")
endif()
run(-DCONFIG=Debug -P build.cmake)
if(EXISTS "${work}/out" OR NOT EXISTS "${cache}/lib/CMakeCache.txt")
    fail("子集或调试验证应保留编译缓存，不能发布安装包")
endif()
file(APPEND "${work}/CMakeLists.txt" [=[

file(WRITE "${CMAKE_CURRENT_SOURCE_DIR}/flags.txt" "${CMAKE_CXX_FLAGS}")
]=])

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
file(READ "${work}/flags.txt" flags)
if(NOT flags MATCHES "GAMETOOLS_TEST_SECOND" OR flags MATCHES "GAMETOOLS_TEST_FIRST" OR
   NOT flags MATCHES "${fast}")
    fail("构建没有使用本次 CXXFLAGS")
endif()
unset(ENV{CXXFLAGS})

# 配置失败时保留上次通过的安装包。
set(platform "${CMAKE_HOST_SYSTEM_NAME}")
if(CMAKE_HOST_WIN32)
    set(platform Win64)
endif()
set(release "${work}/out/${platform}/Release")
set(manifest "${release}/lib/cmake/GameTools/installed.sha256")
file(SHA256 "${manifest}" before)
execute_process(COMMAND "${CMAKE_COMMAND}" "-DCMAKE_TOOLCHAIN_FILE=${work}/missing.cmake" -P build.cmake
    WORKING_DIRECTORY "${work}" RESULT_VARIABLE status OUTPUT_QUIET ERROR_QUIET)
file(SHA256 "${manifest}" after)
if(status STREQUAL "0" OR NOT before STREQUAL after OR EXISTS "${cache}/package")
    fail("配置失败时未能清理临时安装包或保护正式包")
endif()

# 模拟不同构建目录共用同一个 --prefix，并保留同目录的其他文件。
set(prefix "${work}/shared prefix")
file(COPY "${release}/" DESTINATION "${prefix}")
# 模拟版本升级、上次未安装的同名文件和用户修改过的文件。
set(headers "${prefix}/include/gametools/math")
file(RENAME "${math}/old.hpp" "${math}/new.hpp")
file(WRITE "${headers}/new.hpp" "keep")
file(WRITE "${headers}/edited.hpp" "keep")
file(WRITE "${prefix}/lib/keep.txt" "keep")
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
            fail("清理历史头文件时未能区分旧文件与用户文件")
        endif()
        list(REMOVE_ITEM leftover_headers "${headers}/new.hpp" "${headers}/edited.hpp")
    endif()
    if(leftover OR leftover_headers OR NOT EXISTS "${prefix}/lib/keep.txt")
        fail("切换模块时清理范围错误：${disabled}")
    endif()

    # 比较真实归档，防止安装只更新头文件或导出目标，聚合库仍为上个版本。
    run(-E compare_files "${archive}" "${prefix}/lib/${name}")
    run(-S examples -B "${build}/consumer" -DCMAKE_BUILD_TYPE=Debug
        "-DGameTools_DIR=${prefix}/lib/cmake/GameTools")
    run(--build "${build}/consumer" --config Debug --parallel 4)
    gametools_run("${CMAKE_CTEST_COMMAND}" --test-dir "${build}/consumer"
        -C Debug --output-on-failure --no-tests=error)
    file(REMOVE_RECURSE "${build}")
endforeach()
gametools_remove("${cleanup}")
message(STATUS "增量构建、临时包清理、快速浮点和共用安装目录回归通过")
