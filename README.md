# GameTools

GameTools 是供多款游戏按需接入的 **C++ 玩法模块库**。首个目标引擎是 Unreal Engine。优先复用引擎已有能力，适合独立计算的规则和算法可以留给未来的 Godot 项目复用。

> **当前进度**　仓库已建立模块目录和验收场景，尚无可编译的插件。下面列出的是设计范围。

## 与游戏项目如何分工

以玩家在自己的星球上搭建工坊为例，建造模块判断位置和支撑是否有效，背包模块检查能否扣料。游戏项目判断玩家是否有权施工，由服务端复核并一起提交占地与扣料结果。

```mermaid
flowchart TD
    A["游戏项目 · 如 Nautilus"] --> B["客户端 · 放置预览"]
    A --> C["专用服务器 · 权限与提交"]
    B --> D["GameTools · 建造"]
    C --> D
    C --> E["GameTools · 背包"]
    D --> F["Unreal Engine · 碰撞查询"]
    C --> G["游戏存档 · 建筑与库存"]
```

具体任务、物品数值、星球所有权、客户端表现和服务端部署由游戏仓库维护。[查看建造联机验证场景](examples/README.md)

## 模块目录

| 模块 | 目录 | 负责的能力 |
| --- | --- | --- |
| [物品与背包](modules/inventory/README.md) | `inventory` | 堆叠、容量、槽位与物品转移 |
| [装备](modules/equipment/README.md) | `equipment` | 装备槽、穿戴限制与属性来源 |
| [战斗](modules/combat/README.md) | `combat` | 技能执行、命中结算与效果应用 |
| [合成与生产](modules/crafting/README.md) | `crafting` | 配方校验、材料消耗与产出 |
| [经济与交易](modules/economy/README.md) | `economy` | 报价、支付与交易结算 |
| [任务](modules/quest/README.md) | `quest` | 目标计数、进度与领奖条件 |
| [建造](modules/building/README.md) | `building` | 吸附、占地、支撑与放置校验 |
| [破坏](modules/destruction/README.md) | `destruction` | 结构失稳判定与破坏表现 |
| [体素](modules/voxel/README.md) | `voxel` | 分块存储、局部编辑与网格更新 |
| [星球](modules/planet/README.md) | `planet` | 球面坐标、局部朝向与地表分区 |

## 开发原则

- **引擎优先。** 移动预测、网络复制、物理、动画和导航沿用 UE。战斗优先扩展 GAS，破坏表现优先使用 Chaos。
- **按需组合。** 模块显式声明依赖，避免循环引用。游戏项目选择需要的模块，并负责跨模块操作的提交与恢复。
- **按成本复用。** 能直接处理已有数据的计算可以提取为独立 C++。若跨引擎抽象会增加逐帧复制、类型转换或额外调度，保留引擎原生实现。
- **先验证再抽象。** 用实际场景比较耗时、分配和复制量。等第二个引擎有明确接入需求时再补适配代码。

## 目录约定

| 路径 | 内容 |
| --- | --- |
| `modules/<名称>/README.md` | 模块职责、边界和验收场景 |
| `modules/<名称>/unreal/` | UE 插件及其源码，按功能实现 |
| `modules/<名称>/tests/` | 模块规则测试与验证用例 |
| `modules/<名称>/shared/` | 可选，按需提取不依赖引擎的 C++ 算法 |
| `modules/<名称>/godot/` | 可选，实际接入 Godot 时创建 |
| [examples/](examples/README.md) | 多模块集成场景 |
| [docs/](docs/README.md) | 原有技术调研和历史设计资料 |

## 参考资料

[Aftershock](docs/aftershock.md) · [专用服务器](docs/Dedicated-Server.md) · [Luanti](docs/Luanti.md) · [全部研究资料](docs/README.md)

`docs/` 保留原文。旧文中的 `common/`、`core/`、`gameplay/` 属于早期方案。需要沿旧链接阅读时，请从[整理前的文档快照](https://github.com/wangshushadow-boop/GameTools/tree/e9ad5147cc79f51015d2231e0059bfc65b44fe41/docs)进入。当前开发以本页和各模块说明为准。
