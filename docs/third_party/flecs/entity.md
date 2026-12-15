# 实体编号与持久身份

[第三方源码索引](../README.md) · [Flecs 导读](README.md) · [接入与验收](integration.md)

## 跟踪一次创建、销毁和复用

1. [ecs_new](https://github.com/SanderMertens/flecs/blob/4d96152efddea2ea73dfcbfd244756db28ab2c12/src/entity.c#L701) 是公开创建入口。[实体索引分配](https://github.com/SanderMertens/flecs/blob/4d96152efddea2ea73dfcbfd244756db28ab2c12/src/storage/entity_index.c#L303)先比较活跃数量与密集数组大小，有已回收槽位时可直接复用。
2. [ecs_delete](https://github.com/SanderMertens/flecs/blob/4d96152efddea2ea73dfcbfd244756db28ab2c12/src/entity.c#L1318) 请求删除。实际移除时，[索引维护](https://github.com/SanderMertens/flecs/blob/4d96152efddea2ea73dfcbfd244756db28ab2c12/src/storage/entity_index.c#L188)更新位置并[增加代次](https://github.com/SanderMertens/flecs/blob/4d96152efddea2ea73dfcbfd244756db28ab2c12/src/storage/entity_index.c#L212)。同一个槽位可以再次分配，新旧实体的完整值不同。
3. 旧引用的使用者可在所属世界调用 [ecs_is_alive](https://github.com/SanderMertens/flecs/blob/4d96152efddea2ea73dfcbfd244756db28ab2c12/src/entity.c#L2654)核对。只保留低位编号会丢掉区分相邻两次分配的信息。另一个世界中即使碰巧有同值实体，也无法证明它们是同一业务对象。

[上游用例 Entity_is_get_alive_alive](https://github.com/SanderMertens/flecs/blob/4d96152efddea2ea73dfcbfd244756db28ab2c12/test/core/src/Entity.c#L696)先删除再创建，检查完整实体与截断值。这个用例验证了代次的重要性，没有承诺销毁整个世界后编号永不重复。

## 示例　切换区域后同一座工坊如何找回

| 标识 | 生命周期 | 谁持有 |
| --- | --- | --- |
| 建筑 B17 | 从创建到拆除，跨存档 | 游戏自己的持久记录 |
| 世界 W 的加载代次 3 | 一次装载至卸载 | 业务的场景管理逻辑 |
| 完整实体 E | 当前世界中的一次实体生命 | Flecs，业务持有可失效引用 |
| 工单 O7 | 开工至结算和必要的去重期 | 业务的生产记录 |

加载时用 B17 找存档，创建 E 并建立映射。后台计算返回 B17、加载代次和输入修订号，调用方在允许写入的阶段重新查映射。即使 E 还存活，原配方被撤销也可能使结果过期。实体存活检查与业务版本检查各自负责一个问题。

## 验收与停止条件

- 在同一世界删除旧对象并反复创建新对象，旧句柄不能修改新对象。延迟删除要等相应合并点后再验证最终状态。
- 卸载后重新装载 B17，恢复 O7 的进度，建立新的运行映射。跨世界指令只携带业务标识，不能直接拿旧句柄定位。
- 若只需要可持久化编号和少量记录，可继续使用游戏的数据表，不必为分配编号引入 ECS。
