# 地图保存、卸载与重启恢复

[第三方源码索引](../README.md) · [Luanti 导读](README.md) · [移植清单](migration.md)

## 两条写入路径

| 路径 | 源码要点 | 业务上能据此判断什么 |
| --- | --- | --- |
| 周期性批量保存 | [服务端触发](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/server.cpp#L1133)，[ServerMap::save](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/servermap.cpp#L510)按修改等级筛选，遇到首个待保存块才开始批次，结束时关闭批次 | 这个循环里的计数不能直接作为每块成功的回执。调用处未逐块检查返回值 |
| 卸载前保存 | [闲置清理](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/map.cpp#L327)与[容量清理](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/map.cpp#L372)对需要保存的修改执行写入，失败跳过当前块的删除路径 | 若业务允许卸载，应明确保存失败时谁保留脏数据，以及何时重试 |
| 单块写入 | [ServerMap::saveBlock](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/servermap.cpp#L686)写入版本与数据，数据库返回成功才清除修改标记 | 单块写入、批次结束与跨资产交易分别确认 |

[SQLite 批次接口](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/database/database-sqlite3.cpp#L94)与[块读写](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/database/database-sqlite3.cpp#L300)适合用来跟踪具体存储后端。它们无法自动覆盖游戏在另一处持有的钱包、订单和物品归属。

## 格式与恢复

[MapBlock::serialize](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/mapblock.cpp#L388)按版本和磁盘标志分支。可比较[压缩路径](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/mapblock.cpp#L446)与[只为磁盘写入的内容](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/mapblock.cpp#L466)，后者包含静态对象及按版本保存的计时器。网络上能重建外观，不代表拿到了足够重启世界的资料。

**建议的跨模块边界**　区域存档保存地形版本与建筑引用。若工单和库存必须严格一致，确保领取记录、入库和待领状态在约定的提交范围内完成。地图重新加载后按稳定编号恢复关联，不能让旧地图副本覆盖已经确认的资产。

## 故障验证

| 注入时点 | 预期 |
| --- | --- |
| 区块写入失败后尝试回收 | 仍能读取未保存数据，有重试或异常报告 |
| 正在保存修订 8 时产生修订 9 | 若自行改成异步写入，8 的完成不能清除 9 的待保存标记 |
| 工单提交成功、回包前退出 | 重连后按工单查到原结果，库存只增加一次 |
| 旧版存档或未知版本 | 已支持的样本可读，未知版本明确失败并保留原件 |

上游已有[数据库增删读写](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/unittest/test_mapdatabase.cpp#L140)、[位置编码](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/unittest/test_mapdatabase.cpp#L200)及[区块保存与加载](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/unittest/test_mapblock.cpp#L157)样本。项目需要额外验证批次失败、崩溃位置和业务去重。
