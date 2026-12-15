# 每个连接的区块发送与确认

[第三方源码索引](../README.md) · [Luanti 导读](README.md) · [移植清单](migration.md)

## 同一块地图，两份发送进度

甲已经看到 K，乙刚进入。地图只保存一份当前地形，但两条连接各自维护[已确认集合](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/server/clientiface.h#L356)与[发送中集合](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/server/clientiface.h#L390)。甲的确认不会让乙跳过首次发送。

| 时点 | 对照源码 | 含义 |
| --- | --- | --- |
| 选候选 | [GetNextBlocks](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/server/clientiface.cpp#L83)检查[并发发送量](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/server/clientiface.cpp#L116)，按[邻域偏移](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/server/clientiface.cpp#L256)遍历并排除已有记录 | 地图尚未准备时，转到加载流程 |
| 实际发送 | [Server::SendBlocks](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/server.cpp#L2615)汇总候选，[重新检查块与连接](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/server.cpp#L2663)，发送后调用 [SentBlock](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/server/clientiface.cpp#L424) | 能找到目标连接并发出块，尚未获得确认 |
| 收到确认 | [handleCommand_GotBlocks](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/network/serverpackethandler.cpp#L404)读取位置并交给 [GotBlock](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/server/clientiface.cpp#L413) | 只有从发送中集合成功移除的位置才加入已确认集合 |
| 内容过期 | [SetBlockNotSent](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/server/clientiface.cpp#L431)从两类集合清理该位置 | 需要时可以再次进入候选，旧记录不能永久遮挡新内容 |

## 对照一个迟到的确认

[确认包读取代码](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/network/serverpackethandler.cpp#L409)显示数量和位置列表。该路径没有逐块读取应用层修订号。位置被清除且未重新发送时，迟到确认找不到在途记录。仅看这条路径，无法据此推断同位置重新发送后的所有乱序情况，实际还受传输顺序等因素影响。

**GameTools 的可选设计**　若所选协议允许跨批乱序，可将连接代次、世界实例、块位置和修订号一起用于确认，或约束每个位置只存在一个可确认版本。修订 8 在途时块被修改为 9，旧确认至多推进到 8。缺少可用基准时发完整的 9。此例用于设计自己的协议，不能直接替换 Luanti 的线格式。

## 同步范围与验收

- 只同步获准查看的内容。能看见箱子的模型不等于有权读取库存。地图确认也不能用于证明订单已经持久提交。
- 对每条连接分别设定字节和发送中数量预算。慢连接暂停读取时，另一条连接仍应能收到附近的新块。
- 让甲断线并重新进入，乙始终在线。新连接重新建立可见基准，旧连接的确认不能清空新连接的发送任务。再加入修订过期与重复确认，检查缺块、重发次数和内存增长。
- 如果使用完整 Luanti，优先沿用其协议。若只复用[状态同步](../../../core/network/replication/README.md)，上游的候选筛选、在途预算与确认机制可各自独立验证。
