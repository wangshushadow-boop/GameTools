# 在 CMake 项目中调用 GameTools

[示例工程](CMakeLists.txt)通过 `find_package(GameTools CONFIG REQUIRED)` 加载安装包，分别链接已安装的模块。需要全部已启用模块时，直接链接 `GameTools::GameTools` 即可。

| 示例 | 链接目标 | 预期结果 |
| --- | --- | --- |
| [单堆栈转移](transfer.cpp) | `GameTools::Inventory` | 目标还能放两件，请求转入三件并允许部分转移，计划转入两件 |
| [向量旋转](rotate.cpp) | `GameTools::Math` | 绕 Y 轴旋转半圈，方向从 +X 变为 −X |
| [结构脱落](support.cpp) | `GameTools::Destruction` | 切断两端支撑，中间仍相连的 20 和 30 作为一组脱落 |
| [建造吸附](placement.cpp) | `GameTools::Building` | 选中候选 30，占用槽位 11 和 12，保留两个支点 |
| [体素分块](chunk.cpp) | `GameTools::Voxel` | 块长 16，修改单元 `(-1,5,5)` 只改变块 `(-1,0,0)` 的内容，网格还需刷新块 `(0,0,0)` |
| [体素批量编辑](edit.cpp) | `GameTools::Voxel` | 跨块清除一格、填充一格。预览与提交的两条差量一致，重复提交不再刷新 |
| [体素连通片](components.cpp) | `GameTools::Voxel` | 跨块的 5 格墙由顶部一格连接，清除该格后分成两片，每片 2 格 |
| [合成与生产](crafting_recipe.cpp) | `GameTools::Crafting` | 汇总需求、产出和缺料 |
| [属性](attributes_value.cpp) | `GameTools::Attributes` | 合并固定值与基点修正，限幅 |
| [装备](equipment_loadout.cpp) | `GameTools::Equipment` | 检查冲突槽位并列出卸装实例 |
| [战斗](combat_damage.cpp) | `GameTools::Combat` | 单次命中、减免和倒地判定 |
| [战斗训练](combat_training.cpp) | Combat | 对照旧普攻和重击，分两段破盾、扣血和治疗 |
| [调参预览](combat_preview.cpp) | Combat | 命令行调整时序、攻防和体力，打印可重放的参数及结果 |
| [双目标回放](combat_sequence.cpp) | Attributes、Combat、Skill、Action | 同一批接触在不同步长和顺序下结果一致，打断、重发和换代不重复结算 |
| [周期与触发](combat_effects.cpp) | Combat | 刷新、到期、驱散、持续治疗、吸血与反伤由调用方组合 |
| [资源](resource_harvest.cpp) | `GameTools::Resource` | 有限采集与耗尽刷新 |
| [技能](skill_eligibility.cpp) | `GameTools::Skill` | 学习与释放条件、成本和等待时间 |
| [任务](quest_progress.cpp) | `GameTools::Quest` | 接单、累计、达标和交单 |
| [经济与交易](economy_trade.cpp) | `GameTools::Economy` | 整单报价、费用与余额检查 |
| [掉落](loot_draw.cpp) | `GameTools::Loot` | 权重总和与整数票号选择 |
| [动作](action.cpp) | `GameTools::Action` | 缓存换装，在取消窗口内闪避打断攻击，完成后开始换装并验证快照回退 |
| [锯木与换装](workshop.cpp) | Crafting、Inventory、Equipment | 满包暂留木板，腾位后只领一次，换装交还旧件 |
| [装备与命中](equipped_hit.cpp) | Attributes、Combat | 反复穿脱不叠加属性，按当前生命扣减 |
| [首次出航](first_journey.cpp) | Inventory、Crafting、Skill、Resource、Quest、Loot、Economy | 采集、交单、交易、学习、模拟购星与生产的独立账目 |
| [双支点桥面](build_bridge.cpp) | `GameTools::Building` 和 `GameTools::Destruction` | 首次失去两端支撑时移交 `[30,40]`，原址重建并拆柱后只移交 `[31,41]` |
| [跨块切墙](cut_wall.cpp) | `GameTools::Voxel` 和 `GameTools::Destruction` | 单锚墙切断后左片保留，右片连挂件一起脱落。双锚墙两片都保留 |
| [连廊战损](siege_bridge.cpp) | Building、Destruction | 单侧断裂时另一侧仍能支撑，重建后旧命中无效 |
| [改建与破口](siege_wall.cpp) | Building、Destruction、Voxel | 换墙保留挂件，击穿后按剩余支点分组，补洞不召回残件 |
| [蓝图与分载](siege_tower.cpp) | Building、Destruction | 校验蓝图、分配 11 N 载荷，接头超载后平台连挂件掉落 |

在[仓库根目录](../README.md)的 Bash 或 PowerShell 中运行以下命令。Windows 将 `Linux` 换成 `Win64`。库和示例使用同一套工具链。

```sh
cmake -P build.cmake
cmake -S examples -B build/example -DCMAKE_BUILD_TYPE=Release "-DGameTools_DIR=$PWD/out/Linux/Release/lib/cmake/GameTools"
cmake --build build/example --config Release
ctest --test-dir build/example -C Release --output-on-failure --no-tests=error
```

只需要一个模块时，按[首页构建表](../README.md#构建与测试)选择对应的单模块命令和安装目录，替换上面的第一条命令和第二条命令中的 `out/Linux/Release`。CTest 会自动选择对应的示例。

例如，Windows 下仅验证建造模块时，使用 `out/Win64/building-only/Release`。不同安装包建议使用不同的示例构建目录，避免混用 CMake 缓存。

## 战斗调参和回放

在仓库根目录用 PowerShell 构建四个模块和安装包示例。下列可执行文件路径适用于 Win64 的 Visual Studio 生成器。Linux 单配置生成器将安装目录中的 `Win64` 换成 `Linux`，可执行文件为 `build/combat-demo/combat_preview`。

```powershell
cmake "-DONLY=Attributes,Combat,Skill,Action" -P build.cmake
cmake -S examples -B build/combat-demo -DCMAKE_BUILD_TYPE=Release "-DGameTools_DIR=$PWD/out/Win64/attributes-combat-skill-action-only/Release/lib/cmake/GameTools"
cmake --build build/combat-demo --config Release
ctest --test-dir build/combat-demo -C Release -R "^combat_" --output-on-failure --no-tests=error
$preview = "./build/combat-demo/Release/combat_preview.exe"
& $preview --help
& $preview parry_ms=90
& $preview parry_ms=91
& $preview stamina=9
& $preview block_cost=7 block_bp=6000
```

预览器只模拟一次接触，攻防共用 0 ms 起点。默认攻击段为 [100,160)，130 ms 接触，40 ms 开始举盾，招架持续 80 ms。第一行输出可复制的 `name=value` 参数，第二行输出防御、反应、数值变化和首次归零标志。用 `--help` 查看默认值与范围。时间参数在本示例限定为非负 i32 毫秒，库的时段接口支持 i64 毫秒。参数名未知、数字越界、窗口无效均返回非零。

| 调整项 | 相同接触下的预期结果 |
|---|---|
| `parry_ms=90` | 恰好在招架右端点，格挡后伤害 45。吸盾 30、扣血 15 |
| `parry_ms=91` | 接触仍在招架窗内，无伤害且不消耗格挡体力 |
| `stamina=9` | 比成本少 1，破防后倒地，同时记录破盾和失衡 |
| `block_cost=7 block_bp=6000` | 剩余体力 3，吸盾 30、扣血 6 |
| `end_ms=130` | 攻击段已结束，输出 `outcome=Miss` |

多段动作见 [combat_sequence.cpp](combat_sequence.cpp) 的 `Tuning` 和 `tune_and_replay`。回放开始时复制参数。把第一段起点从 100 ms 调到 110 ms 后，第一笔有效接触推迟到 150 ms，乙的闪避已经结束。修改成本和格挡比例只影响新回放。游戏可以在这个边界接入调试面板，并按配置版本保存输入和接触记录。

## 建筑战损

用 `cmake "-DONLY=Destruction,Building,Voxel" -P build.cmake` 构建三个模块。按上文配置示例时，Windows 使用 `out/Win64/destruction-building-voxel-only/Release`。在安装包示例的 CTest 命令末尾加 `-R "^siege_"` 可只跑这三项。

1. [连廊](siege_bridge.cpp)从接头生成候选，再用放置计划建图。两次命中累计打断左接头，右端预算恰好够到最远一跨。另一侧失效时模拟一次残件创建失败，检查原图、回执和耐久，再成功移交和重建。
2. [改建与破口](siege_wall.cpp)将同一次命中的重复碰撞格合并，每发分别扣减防护。第一发只写伤痕，第二发清除中列。缺块、旧版本、片段编号耗尽和残件准备失败均不提交。示例版本覆盖伤痕在内的整个试验快照。
3. [蓝图](siege_tower.cpp)先复核整批占位和配对，再复核结构和材料。平台的两个接头分别承担 6 N、5 N。打断左侧后，右侧容量为 8 N 时超载，11 N 时保持。另一组测试按剩余耐久降低接头容量，验证未直接归零也可能引起坍塌。

## 双支点桥面联合验证

启用建造和结构破坏时，仓库内的 `aggregate.build_bridge` 通过聚合库调用两个模块，安装后的 `build_bridge` 则链接两个独立模块库。两者运行同一份示例。任意一个模块关闭时，两处均跳过该示例。

1. 从空场放置两个地基、两根柱和两片桥面。示例用放置计划中的槽位、锚定状态和接头构造静态图。抢占桥面一个槽位的请求失败，原图和占位不变。
2. 断开左接头，修复后断开右接头，桥面始终有一条支撑路径。再次断开左接头时，中缝完整，两片桥面一起脱落。
3. 根据实际脱落组释放节点、槽位和关联连接，清理断边记录。重新求解不再产生残件，旧桥面也无法为新构件提供支撑。
4. 用新节点和接头 ID 在相同槽位重建。旧节点 ID 无法拆除新桥面。主动拆第一根柱时仍稳定，拆最后一根柱时只移交新桥面，最后仅剩两个地基。

在 Windows 仓库根目录可仅启用这两个模块。Linux 将 `Win64` 换成 `Linux`。

```sh
cmake -DGAMETOOLS_BUILD_INVENTORY=OFF -DGAMETOOLS_BUILD_MATH=OFF -DGAMETOOLS_BUILD_VOXEL=OFF -P build.cmake
cmake -S examples -B build/example-bridge -DCMAKE_BUILD_TYPE=Release "-DGameTools_DIR=$PWD/out/Win64/destruction-building-only/Release/lib/cmake/GameTools"
cmake --build build/example-bridge --config Release
ctest --test-dir build/example-bridge -C Release -R "^build_bridge$" --output-on-failure --no-tests=error
```

示例只验证连通性。地面接触和可接合点由试验场景给出，未计算承载上限、弯矩或刚体运动。

## 跨块切墙联合验证

[切墙示例](cut_wall.cpp)在块长 16 的网格中使用一面 5 × 3 × 1 的墙。墙占 `x = −2…2, y = 0…2, z = 0`，左下角有地面锚点。右侧挂件通过一个显式接头连接到 `(2,1,0)`，自身没有支撑。挂件单独计入脱落组，墙格总数仍为 15。

| 操作 | 保留墙格 | 主动删除墙格 | 本次移交 |
| --- | --- | --- | --- |
| 在完整墙中央开两格门洞 | 13，顶排仍连通 | 2 | 无 |
| 补洞后重复修补 | 15，重复操作保留片段 ID | 0 | 无 |
| 单锚墙清除中列 | 左侧 6 格 | 3 | 右侧 6 格和挂件为一组 |
| 右片移交后补回中列 | 9 | 0 | 无，右片和挂件仍在静态结构外 |
| 双锚墙清除中列 | 12，左右各 6 格 | 3 | 无，挂件连接右片 |
| 双锚墙补回中列 | 15，两片合一 | 0 | 无，两个锚点和挂件接头都映射到新片段 |
| 完整墙挖掉唯一锚点格 | 0 | 1 | 其余 14 格与挂件为一组 |
| 完整墙挖掉挂件接触格 | 14 | 1 | 仅挂件 |

示例先用 `apply_edits` 编辑暂存副本，再对完整构件调用 `label_components`。每次实际改形都为各片分配新节点 ID，按接触格重新关联锚点和接头。调用 `analyze_support` 后逐组移出静态结构，再次求解应无新增残件。写入冲突或数据不完整时丢弃暂存副本。

**移交后重新核对刷新范围。** 直接编辑的差量只覆盖玩家改动的格子。示例比较编辑前与移交后的静态材料，再将全部变化格传给 `affected_chunks`。单锚墙切除中列后，右片与中列在同一块，共改变一块内容、刷新四块网格。挖掉唯一锚点时，左块的单格编辑导致整墙脱落，最终两块内容都改变，需刷新六块网格。

独立对照从编辑前的墙和原始请求出发，逐格遍历共面邻居和挂件接头，分别核对静态成员、主动删除格及每个脱落组。所有场景沿 X 平移 16 格再跑一次。示例验证纯 C++ 规则，未涉及静载、碰撞、刚体运动或联机。

常规测试运行上述固定场景。运行 `cut_wall --exhaustive` 可在原点穷举单锚和双锚墙的全部切除组合，也可通过[安装包对照工程](../tests/verification/README.md)运行 `check.t2`。

仓库内的 `aggregate.cut_wall` 链接聚合库，安装示例 `cut_wall` 链接两个模块库。缺少任一依赖时，两处均跳过。Windows 下可单独验证这两个模块，Linux 将 `Win64` 换成 `Linux`。

```sh
cmake -DGAMETOOLS_BUILD_INVENTORY=OFF -DGAMETOOLS_BUILD_MATH=OFF -DGAMETOOLS_BUILD_BUILDING=OFF -P build.cmake
cmake -S examples -B build/example-wall -DCMAKE_BUILD_TYPE=Release "-DGameTools_DIR=$PWD/out/Win64/destruction-voxel-only/Release/lib/cmake/GameTools"
cmake --build build/example-wall --config Release
ctest --test-dir build/example-wall -C Release -R "^cut_wall$" --output-on-failure --no-tests=error
```
