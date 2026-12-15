# Flecs 与 Luanti 源码复用指南

[设计文档](../README.md) · [模块边界](../framework.md) · [开源选型](../open_source.md)

**结论**　Flecs 按原库接入，先让业务直接调用上游 API。Luanti 按功能拆开评估。优先验证噪声、随机序列和邻近区块枚举，保留地图加载、同步与持久化的行为用例。GameTools 无需拥有客户端或服务器主循环。

## 分析基线

| 源码 | 固定版本 | 建议从哪里开始 |
| --- | --- | --- |
| [Flecs](flecs/README.md) | [4d96152efd](https://github.com/SanderMertens/flecs/tree/4d96152efddea2ea73dfcbfd244756db28ab2c12)，[头文件版本](https://github.com/SanderMertens/flecs/blob/4d96152efddea2ea73dfcbfd244756db28ab2c12/include/flecs.h#L34) 4.2.0 | [接入方案](flecs/integration.md) → [调度与时间](flecs/pipeline.md) → [实体寿命](flecs/entity.md) |
| [Luanti](luanti/README.md) | [b9f2853b39](https://github.com/luanti-org/luanti/tree/b9f2853b39cef24b8c10b419a831c2819728486d)，[构建文件](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/CMakeLists.txt#L16) 5.19.0 开发快照 | [移植清单](luanti/migration.md) → [依赖](luanti/dependencies.md) → [区块加载](luanti/streaming.md) |

本次直接阅读两个仓库的上述提交。源码链接均指向提交快照，可在对应版本的本地仓库按符号或行号对照。文中“上游测试”指已有测试代码，“验收”指建议补充的用例。当前未编译、运行测试、压测、复制第三方源码或引入构建依赖。

## 按实际问题选择

| 想解决的问题 | 首选方案 | 可以暂缓的工作 |
| --- | --- | --- |
| 遍历同一类活跃对象 | 数据量小时先跑普通对象。需要批量筛选时使用 [Flecs 查询](flecs/query.md) | 包装全部 ECS API、建立两套调度器 |
| 把地图分片、按距离加载 | [空间坐标](luanti/chunk.md)和[请求合并](luanti/streaming.md)可分别验证 | 仅因地图大就引入体素或完整 Luanti |
| 玩家能改变任意地形 | 先比较[紧凑体素存储](luanti/voxel.md)与[整套引擎](../luanti-integration.md)的功能覆盖 | 把所有方块都建成实体 |
| 离线生产与领取 | [计时器](luanti/timer.md)只负责唤醒，游戏确认有效工作量，[容器](luanti/inventory.md)负责容量 | 依赖回调次数计算产量 |
| 多人重连、重载、跨区 | 区分[连接确认](luanti/networking.md)、[保存结果](luanti/persistence.md)和业务编号 | 让任意一种确认代替另外两种 |

## 卸载中的工坊

以一个通用加工建筑为例。业务给它分配持久编号 B17，位置由世界 W 下的区块 K 保存，加载代次为 3。若已选择 Flecs，可把它映射成运行实体 E。只有工单 O7 决定本次能否发货。以下是组合建议，两套上游没有内建这条联动流程。

1. **加载**　先恢复 B17 和 O7 的记录，再建立运行实体与空间索引。地图中只保存位置和必要数据。玩家可见性与操作权限分别检查。
2. **运行**　选择一个推进来源。若业务每步调用 Flecs 的生产系统，地图计时器只发唤醒请求。若只需要稀疏的到期事件，省掉每步的实体扫描。
3. **卸载**　暂停该实例的新写入，保存工单的已结算时点与实际产物。写入失败保留待保存状态，成功后解除映射并释放 E。
4. **重载**　B17 仍在，加载代次改为 4。旧代次的计算结果不得写回。已提交的经济操作要按 O7 查询结果，不能因旧回调失效而重新发货。
5. **验收**　两个观察者重连、一个旧任务迟到、一次领取回包丢失。应恢复一座建筑、一个有效工单和一份产物。两人能否看见库存由业务单独决定。

## 如何作出引入决定

先写可复现的业务输入和预期结果，再比较普通实现、直接使用上游、独立提取三种成本。统一负载、编译模式与硬件，报告正确性、峰值内存、耗时分位数、额外依赖和升级补丁。若只复用行为，保留测试与设计说明即可。若使用源码，按[引入与维护规则](../open_source.md#源码与依赖怎样进入仓库)记录文件、版本、许可与分发材料。
