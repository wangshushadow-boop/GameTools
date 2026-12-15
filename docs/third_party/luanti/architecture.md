# 从一次接近地图边缘追踪引擎分工

[第三方源码索引](../README.md) · [Luanti 导读](README.md) · [移植清单](migration.md)

## 主循环与后台工作的交界

一位玩家走出已有地形，另一位留在原地。真正要维护的是共享地图和两个不同的可见集合。把三者合成一个“已加载”布尔值，会让未收过地图的玩家错过更新。

| 入口 | 读取和修改什么 | 边界 |
| --- | --- | --- |
| [Server::AsyncRunStep](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/server.cpp#L668) | 组织发送、[环境推进与地图维护](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/server.cpp#L742) | 各环节有不同节奏。某次发送请求与某次模拟结果并非一一对应 |
| [RemoteClient::GetNextBlocks](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/server/clientiface.cpp#L83) | 按当前连接选择候选，跳过发送中和已确认位置 | 同一地图可以服务多个连接 |
| [EmergeManager](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/emerge.h#L116) | 汇总区块请求，交后台读取或生成 | 结果尚未完成时，游戏不能把空缺当作可用空地 |
| [ServerMap](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/servermap.cpp#L201) | 为生成区域准备数据，合并生成结果并管理保存 | 生成线程使用的工作区域可能比请求的单块更大 |
| [ServerEnvironment](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/serverenvironment.cpp#L912) | 维护活动范围，恢复对象并安排计时器 | 已加载的数据可以暂时不模拟 |
| [Map::timerUpdate](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/map.cpp#L296) | 根据引用、闲置和数量限制评估卸载 | 对需要保存的脏块检查写入结果 |

## 同一位置的四个独立判断

- **驻留**　从内存能否取到有效块。生成边界、缓存和预取都可能让无人观察的块驻留。
- **活动**　是否需要推进对象或计时器。上游 [ActiveBlockList::update](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/serverenvironment.cpp#L85)和连接发送列表有各自用途。
- **可见**　某个连接是否应该取得这块数据。连接离开后，其他观察者仍可能使用同一块。
- **权限**　某个角色能否操作这里的容器或建筑。知道位置并不授予写入能力。

## 给 GameTools 的建议

现有[世界管理](../../../core/runtime/world/README.md)可以提供实例隔离，[空间查询](../../../core/spatial/query/README.md)可以枚举候选，[状态同步](../../../core/network/replication/README.md)可处理连接差异。调用顺序和活动判定留在使用方。单机程序可以跳过连接，地图编辑器可以跳过活动模拟。

**验收**　甲乙同时观察 K，甲离开，乙仍能收到更新。关闭乙的建造权限后仍可看到 K。两人都离开后，只有满足保存与释放条件才回收 K。
