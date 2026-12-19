# 安装包对照与计时

本工程独立链接 [GameTools](../../README.md) 安装包。常规构建和 CTest 仍可单独运行。这里提供更大范围的正确性对照和单线程计时，便于在修改算法后复测。

## 运行

在仓库根目录执行以下 PowerShell 命令。Linux 将 `Win64` 换成 `Linux`。B1 距离和 V1 的参考数据由 Python 3 标准库生成，配置时可用 `-DPython3_EXECUTABLE=解释器绝对路径` 指定解释器。生成的文件只写入构建目录。

```powershell
cmake -P build.cmake
cmake -S tests/verification -B build/verification/out -DCMAKE_BUILD_TYPE=Release "-DGameTools_DIR=$PWD/out/Win64/Release/lib/cmake/GameTools"
cmake --build build/verification/out --config Release --parallel
ctest --test-dir build/verification/out -C Release -V --no-tests=error
```

全量安装包注册 7 项对照和 8 项计时。只跑正确性可在最后一条命令后加 `-LE benchmark`，只测性能用 `-L benchmark`。仅复核建造规则用 `-R "^check[.](b1|distance)$"`。验证单模块时改用对应的安装路径和独立的构建目录，缺少依赖的项目会跳过。

## 对照内容

| CTest 名称 | 参考方法 | 覆盖范围 |
| --- | --- | --- |
| [check.b1](checks/b1.cpp) | 整数平方距离与有序集合 | 73,728 组放置、拒绝与置换，共 147,456 次调用 |
| [check.distance](checks/distance.cpp) | [Python 任意精度整数](checks/generate_distance.py)计算三轴平方距离，二分查找能覆盖最近候选的最小半径 | 固定种子 20261218，覆盖相邻半径、非零目标、真平局、次正规数及极大坐标，每组交换候选顺序再试一次 |
| [check.d1](checks/d1.cpp) | Warshall 传递闭包 | 11,895 种图和固定点组合，共 281,259 次调用 |
| [check.v1](checks/v1.cpp) | [Python 整数](checks/generate.py)计算分块、索引与刷新范围 | 4,289 条输入，包含 64 位整数边界 |
| [check.v2](checks/v2.cpp) | 遍历区域和六面邻居 | 37,912 组预览、提交及逆序操作，核对拒绝时的输入状态 |
| [check.v3](checks/v3.cpp) | 曼哈顿距离与传递闭包 | 5 种形状、4 个起点，共 442,368 次调用 |
| [check.t2](../../examples/cut_wall.cpp) | `cut_wall --exhaustive` 逐格对照支撑图 | 15 格墙的所有切除子集，分别使用单锚、双锚，共 65,536 组 |

## 计时口径

[计时程序](benchmarks/)各自独立链接，按同一[测量方法](benchmarks/benchmark.hpp)预热 32 轮、计时 501 轮，报告中位数和 P95。每轮核对输出，输入重置、核对和结果销毁都在计时区间外。另跑一轮统计本线程普通 `operator new`，返回结果仍存活时已释放的分配计为临时分配。该指标不包含栈空间或专用分配器。

CTest 串行运行各项计时。比较性能时使用相同机器、编译器、配置和输入，留意输出中每轮调用次数与单位。耗时随环境波动，测试只检查结果正确性。

### 合成、属性、战斗与掉落

[bench.p01](benchmarks/p01.cpp) 在四个模块都安装时启用。每个样本调用 128 次，取五轮样本中位数的中位数。Intel Core Ultra 9 285K、Win64、MSVC 19.44、Release 的一次本机结果如下，单位为纳秒/次。最后一列为每个样本的结果校验和。

| 项目 | 规模 | 中位耗时 | 校验和 |
| --- | --- | --- | --- |
| 属性修正项 | 0 / 8 / 64 | 6.25 / 10.94 / 22.66 | 20928 / 21952 / 29120 |
| 配方行 | 1 / 16 / 128 | 40.62 / 65.62 / 311.72 | 512 / 512 / 512 |
| 掉落条目 | 1 / 16 / 256 | 7.03 / 11.72 / 108.59 | 0 / 1920 / 32640 |
| 角色命中 | 1 | 2.34 | 9600 |

上述样本的普通 new 分配计数均为零。结果不含游戏引擎和网络开销，计时不作为通过门槛。

### 动作

[bench.action](benchmarks/action.cpp) 每个样本执行 128 次。查询以组 0 与其余组互斥、组 0 正在攻击且允许闪避为输入。双组完整循环从开始依次经过推进、缓存、打断、完成、取出和恢复快照，校验和 384。Intel Core Ultra 9 285K、Win64、MSVC 19.38、Release，单位为纳秒/次。

| 项目 | 中位耗时 | P95 | 普通 new 调用次数 |
| --- | ---: | ---: | ---: |
| 准入 1 组 | 10.16 | 10.16 | 0 |
| 准入 2 组 | 12.50 | 13.28 | 0 |
| 准入 8 组 | 28.12 | 28.91 | 0 |
| 准入 64 组 | 193.75 | 194.53 | 0 |
| 双组完整循环 | 116.41 | 128.12 | 0 |
