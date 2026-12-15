# 游戏服务器架构学习文档

三篇文章从同一个问题出发。玩家发出操作后，服务器怎样决定结果、通知其他人，并在掉线或重启后保留应该保留的状态？

| 阅读顺序 | 文档 | 适合解决的问题 |
| --- | --- | --- |
| 01 | [Dedicated Server 专用游戏服务器详细设计](Dedicated-Server.md) | 从零设计一台专用服务器。理解权威状态、模拟步、房间、同步、存档和部署的取舍。 |
| 02 | [TrinityCore 架构与源码导读](TrinityCore.md) | 沿 3.3.5 分支的实际代码，理解持续世界中的会话、地图、角色、脚本、交易和副本恢复。 |
| 03 | [AzerothCore 架构设计与源码导读](AzerothCore.md) | 从登录欢迎语和周末经验奖励出发，理解模块装配、钩子协作、地图调度、数据库迁移与存档。 |

## 按问题对照阅读

| 主题 | 通用设计 | TrinityCore 实现 | AzerothCore 实现 |
| --- | --- | --- | --- |
| 进程与模块如何划分 | [整体架构](Dedicated-Server.md#整体架构) | [目录结构](TrinityCore.md#目录结构) | [整体架构](AzerothCore.md#整体架构) · [目录结构](AzerothCore.md#目录结构) |
| 一次请求何时执行 | [模拟主循环](Dedicated-Server.md#模拟主循环) | [消息分派](TrinityCore.md#网络消息如何分派) · [世界循环](TrinityCore.md#世界循环与线程模型) | [消息分派](AzerothCore.md#消息分派) · [世界与地图调度](AzerothCore.md#世界与地图调度) |
| 队友怎样收到治疗结果 | [一次治疗的完整路径](Dedicated-Server.md#一次治疗的完整路径) | [技能执行](TrinityCore.md#一次治疗如何生效) · [可见性与同步](TrinityCore.md#可见性与状态同步) | [治疗结算](AzerothCore.md#一次治疗如何生效) · [移动与可见性](AzerothCore.md#移动与可见性) |
| 断线和重启后恢复什么 | [断线与恢复](Dedicated-Server.md#断线与恢复) | [魔枢副本案例](TrinityCore.md#魔枢副本案例) · [数据库与持久化](TrinityCore.md#数据库与持久化) | [魔枢副本案例](AzerothCore.md#魔枢副本案例) · [存档与交易](AzerothCore.md#存档与交易) |

第一篇给出一种可选的参考设计，后两篇分析特定版本的真实实现。对照时尤其留意时间推进、移动信息来源和数据库提交时机的差异。

## 专题阅读

想学习如何将独立功能接入已有服务器，可以从 [AzerothCore 模块装配](AzerothCore.md#模块如何装配) 和 [钩子的调用契约](AzerothCore.md#钩子的调用契约) 开始，再跟踪两个实际模块。

- [登录欢迎语](AzerothCore.md#登录欢迎语) 展示一个模块如何注册脚本、读取配置、响应登录并发送本地化文字。
- [周末经验奖励](AzerothCore.md#周末经验奖励) 展示同一笔奖励如何经过多个钩子，以及为什么要在发放前记录满级判断。
