# 单堆栈转移

[GameTools](../README.md) · [接口定义](../modules/inventory/include/gametools/inventory/transfer.hpp)

来源有 5 件，目标已有 8 件，上限 10 件。请求转入 3 件时，默认整笔拒绝，允许部分转移时可转入 2 件。

```cpp
#include <gametools/inventory/transfer.hpp>

int main() {
    using namespace gametools::inventory;
    const auto plan = plan_transfer(5, 8, 10, 3, TransferPolicy::AllowPartial);
    return plan.status == TransferStatus::Success && plan.quantity == 2 ? 0 : 1;
}
```

在仓库根目录运行 `cmake -P build.cmake` 完成 Release 构建和安装。将示例保存为 `build/transfer.cpp`，再用同一套工具链验证安装产物。

Windows 使用 VS 2022 x64 开发者 PowerShell 和 MSVC 14.44。

```powershell
cl /std:c++20 /utf-8 /EHsc /MD /Iout/Win64/Release/include build/transfer.cpp out/Win64/Release/lib/GameTools.lib /Fobuild/transfer.obj /Febuild/transfer.exe
.\build\transfer.exe
```

Linux 将 `CXX` 指向构建时使用的 Clang。使用 v26 SDK 时可直接执行以下命令，使用系统编译器时将第一行改为 `export CXX=clang++-20` 或实际路径。

```bash
export CXX="$LINUX_MULTIARCH_ROOT/x86_64-unknown-linux-gnu/bin/clang++"
"$CXX" -std=c++20 -Iout/Linux/Release/include build/transfer.cpp out/Linux/Release/lib/libGameTools.a -o build/transfer
./build/transfer
```

程序退出码为 0 表示验证通过。返回的计划不会修改库存。服务端在提交前要重新检查权限、物品类型和槽位版本，并同时更新来源和目标。
