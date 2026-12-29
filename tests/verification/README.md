# 安装包对照与计时

本工程独立链接 [GameTools](../../README.md) 安装包。常规构建和 CTest 仍可单独运行。这里提供更大范围的正确性对照和单线程计时，便于在修改算法后复测。

## 运行

在仓库根目录运行 `cmake -DVERIFY=ON -P build.cmake`，即可在常规构建和测试后运行独立对照和计时。加上 `-DEXAMPLES=ON` 可一并运行[安装包示例](../../examples/README.md)。仅验证战斗模块时可运行 `cmake -DONLY=Combat -DVERIFY=ON -P build.cmake`，缺少依赖的项目会跳过。脚本保留增量编译缓存，结束后清理临时安装包。

常规构建无需 Python。B1 距离和 V1 的参考数据由 Python 3 标准库生成，只写入构建目录。

如需筛选用例或反复计时，可用以下 PowerShell 命令手动链接全量 Release 包。Linux 将 `Win64` 换成 `Linux`。配置验证工程时可用 `-DPython3_EXECUTABLE=解释器绝对路径` 指定解释器。手动创建的 `build/verification/out` 由调用方管理。

```powershell
cmake -P build.cmake
cmake -S tests/verification -B build/verification/out -DCMAKE_BUILD_TYPE=Release "-DGameTools_DIR=$PWD/out/Win64/Release/lib/cmake/GameTools"
cmake --build build/verification/out --config Release --parallel
ctest --test-dir build/verification/out -C Release -V --no-tests=error
```

只跑正确性可在最后一条命令后加 `-LE benchmark`，只测性能用 `-L benchmark`。仅复核吸附用 `-R "^check[.](b1|distance)$"`。

构建阶段的 `public_headers` 目标逐个编译已安装的公开头，检查自包含和中文注释兼容性。每个头单独编译，不继承本工程随后添加的 MSVC `/utf-8`。

在 MSVC 19.38 上，若 `building/anchors.hpp`、`building/projection.hpp`、`building/rigid.hpp` 或 `math/rotation.hpp` 因默认代码页误读中文注释而编译失败，可显式指定 UTF-8 复测。该命令也会给 `public_headers` 指定编码，因此不能用其通过结果证明默认编码兼容。

```powershell
cmake "-DCMAKE_CXX_FLAGS=/utf-8 /EHsc" -DEXAMPLES=ON -DVERIFY=ON -P build.cmake
```

## 对照内容

| CTest 名称 | 参考方法 | 覆盖范围 |
| --- | --- | --- |
| [check.combat](checks/combat.cpp) | 商余缩放、按生命与盾总量回填、逐毫秒枚举、独立防御判定 | 72,000 组攻击、484 组治疗、11,115 组窗口、7,050 组短缓冲区、6,912 组防御，另测极值、非法输入与置换 |
| [check.b1](checks/b1.cpp) | 整数平方距离与有序集合 | 73,728 组放置、拒绝与置换，共 147,456 次调用 |
| [check.stock](checks/stock.cpp) | 穷举库存允许的全部用量组合，比较整根优先级、总长和根数 | 275,400 组规格、库存、跨度、锁档和根数上限组合，检查拒绝时输出不变 |
| [check.distance](checks/distance.cpp) | [Python 任意精度整数](checks/generate_distance.py)计算三轴平方距离，二分查找能覆盖最近候选的最小半径 | 固定种子 20261218，覆盖相邻半径、非零目标、真平局、次正规数及极大坐标，每组交换候选顺序再试一次 |
| [check.d1](checks/d1.cpp) | Warshall 传递闭包 | 11,895 种图和固定点组合，共 281,259 次调用 |
| [check.d3](checks/d3.cpp) | 穷举简单路径并逐牛顿轮流分载 | 固定种子 20261219 的 10,000 张六节点图，核对支撑状态、最优路径、各节点和边载荷 |
| [check.v1](checks/v1.cpp) | [Python 整数](checks/generate.py)计算分块、索引与刷新范围 | 4,289 条输入，包含 64 位整数边界 |
| [check.v2](checks/v2.cpp) | 遍历区域和六面邻居 | 37,912 组预览、提交及逆序操作，核对拒绝时的输入状态 |
| [check.v3](checks/v3.cpp) | 曼哈顿距离与传递闭包 | 5 种形状、4 个起点，共 442,368 次调用 |
| [check.v4](checks/v4.cpp) | 完整区域逐格几何查询与稠密耐久表 | 7,056 组球柱范围、命中上限、目标去重、清格和修补 |
| [check.t2](../../examples/cut_wall.cpp) | `cut_wall --exhaustive` 逐格对照支撑图 | 15 格墙的所有切除子集，分别使用单锚、双锚，共 65,536 组 |
| [check.t6](checks/t6.cpp) | 完整 D1、复用索引、零损耗 D3 和无超载 D5 互相核对 | 8,192 次拓扑查询与 256 次跨块桥面编辑。对照逐格图和片段图，检查重放和旧版本拒绝 |

## 计时口径

[计时程序](benchmarks/)各自独立链接，按同一[测量方法](benchmarks/benchmark.hpp)预热 32 轮、计时 501 轮，报告中位数和 P95。每轮核对输出，输入重置、核对和结果销毁都在计时区间外。另跑一轮统计本线程普通 `operator new`，返回结果仍存活时已释放的分配计为临时分配。该指标不包含栈空间或专用分配器。

CTest 串行运行各项计时。比较性能时使用相同机器、编译器、配置和输入，留意输出中每轮调用次数与单位。耗时随环境波动，测试只检查结果正确性。

[bench.planet](benchmarks/planet.cpp) 在 Planet 和 Terrain 都安装时启用。每轮分别测 4、6 级球网的 512 次面心定位，以及一个 24 米区块含差分邻点的 27³ 次密度、路径和挖洞组合采样。区块计时逐点计算，不含建网、网格提取、引擎碰撞与同步。

[bench.slots](benchmarks/slots.cpp) 在占满的 35 格背包中交替替换两种材料，保留其他六种材料的拆堆。每轮调整 128 次，耗时按单次报告。

### 建造与战损

- [bench.building](benchmarks/building.cpp) 分别测姿态生成、替换、批量放置和定长拼接。拼接每轮调用 128 次，其余每轮一次。[bench.breach](benchmarks/breach.cpp) 单独测范围选格、伤痕和完整区域重标。
- [bench.stability](benchmarks/stability.cpp) 用 512、2,048 节点的八层网格分别测试有向传播、分载和连锁失效。[bench.siege](benchmarks/siege.cpp) 测合并与分次断边、耐久、索引构建和复用。默认网格 2,048 节点，按上面 Win64 命令构建后运行 `./build/verification/out/Release/bench_siege.exe --large` 可加测 8,192、32,768 节点。八次累计查询在同一个样本中保留八份结果，前七次均无脱落。
- 本机测量和使用边界见[建造](../../modules/building/README.md)、[结构破坏](../../modules/destruction/README.md)和[体素](../../modules/voxel/README.md)。上述测试不包括服务器请求、网络或引擎调用。

### 角色战斗

[bench.combat](benchmarks/combat.cpp) 和 [check.combat](checks/combat.cpp) 只依赖 `GameTools::Combat`。在上文 CTest 命令加 `-R "^(check|bench)[.]combat$"` 即可单独运行。每个计时样本调用 128 次，使用预建分量表和窗口缓冲区，核对校验和与普通 new 次数。以下两节使用 Intel Core Ultra 9 285K、Win64、MSVC 19.38、Release 全量安装包，显式指定 UTF-8，单位为纳秒/次。

| 入口 | 输入 | 中位数 | P95 |
|---|---|---:|---:|
| resolve_strike | 1 / 4 / 16 个分量 | 25.00 / 28.12 / 44.53 | 25.78 / 28.12 / 45.31 |
| resolve_heal | 满血 / 有效治疗 | 5.47 / 5.47 | 6.25 / 6.25 |
| collect_hit_slices | 0 / 2 / 16 段 | 13.28 / 25.00 / 98.44 | 14.06 / 25.78 / 99.22 |
| resolve_contact | 命中 / 招架 / 格挡 / 破防 | 21.88 / 21.88 / 21.88 / 21.88 | 21.88 / 21.88 / 22.66 / 22.66 |

已测样本的普通 new 计数均为零。计时包含结果读取与校验和累加，不含引擎碰撞、回放容器、日志或网络，不用来推算服务器并发量。

### 合成、属性、战斗与掉落

[bench.p01](benchmarks/p01.cpp) 在四个模块都安装时启用。每个样本调用 128 次，取五轮样本中位数的中位数。最后一列为每个样本的结果校验和。

| 项目 | 规模 | 中位耗时 | 校验和 |
| --- | --- | --- | --- |
| 属性修正项 | 0 / 8 / 64 | 6.25 / 10.94 / 22.66 | 20928 / 21952 / 29120 |
| 配方行 | 1 / 16 / 128 | 40.62 / 64.84 / 310.16 | 512 / 512 / 512 |
| 掉落条目 | 1 / 16 / 256 | 7.03 / 11.72 / 108.59 | 0 / 1920 / 32640 |
| 单分量伤害 | 1 | 25.78 | 9600 |

已测样本的普通 new 分配计数均为零。结果不含游戏引擎和网络开销，计时不作为通过门槛。

### 动作

[bench.action](benchmarks/action.cpp) 每个样本执行 128 次。查询以组 0 与其余组互斥、组 0 正在攻击且允许闪避为输入。双组完整循环从开始依次经过推进、缓存、打断、完成、取出和恢复快照，校验和 384。Intel Core Ultra 9 285K、Win64、MSVC 19.38、Release，单位为纳秒/次。

| 项目 | 中位耗时 | P95 | 普通 new 调用次数 |
| --- | ---: | ---: | ---: |
| 准入 1 组 | 10.16 | 10.16 | 0 |
| 准入 2 组 | 12.50 | 13.28 | 0 |
| 准入 8 组 | 28.12 | 28.91 | 0 |
| 准入 64 组 | 193.75 | 194.53 | 0 |
| 双组完整循环 | 116.41 | 128.12 | 0 |
