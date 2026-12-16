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

将示例保存为 `transfer.cpp`。在仓库根目录完成首页的构建和安装后，可以用以下命令独立验证头文件和静态库。

```bash
c++ -std=c++17 -Iout/include transfer.cpp out/lib/libGameTools.a -o build/transfer
./build/transfer
```

返回的计划不会修改库存。服务端在提交前要重新检查权限、物品类型和槽位版本，并同时更新来源和目标。
