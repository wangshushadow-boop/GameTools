# 在 CMake 项目中调用 GameTools

[示例工程](CMakeLists.txt)通过 `find_package(GameTools CONFIG REQUIRED)` 加载安装包，分别链接已安装的模块。需要全部已启用模块时，直接链接 `GameTools::GameTools` 即可。

| 示例 | 链接目标 | 预期结果 |
| --- | --- | --- |
| [单堆栈转移](transfer.cpp) | `GameTools::Inventory` | 目标还能放两件，请求转入三件并允许部分转移，计划转入两件 |
| [向量旋转](rotate.cpp) | `GameTools::Math` | 绕 Y 轴旋转半圈，方向从 +X 变为 −X |

在[仓库根目录](../README.md)的 Bash 或 PowerShell 中运行以下命令。Windows 将 `Linux` 换成 `Win64`。库和示例使用同一套工具链。

```sh
cmake -P build.cmake
cmake -S examples -B build/example -DCMAKE_BUILD_TYPE=Release "-DGameTools_DIR=$PWD/out/Linux/Release/lib/cmake/GameTools"
cmake --build build/example --config Release
ctest --test-dir build/example -C Release --output-on-failure --no-tests=error
```

只需要一个模块时，替换第一条命令和第二条命令中的安装目录。CTest 会自动选择对应的示例。

| 模块 | 构建与安装 | 替换 `out/Linux/Release` 为 |
| --- | --- | --- |
| 仅背包 | `cmake -DGAMETOOLS_BUILD_MATH=OFF -P build.cmake` | `out/Linux/inventory-only/Release` |
| 仅数学 | `cmake -DGAMETOOLS_BUILD_INVENTORY=OFF -P build.cmake` | `out/Linux/math-only/Release` |
