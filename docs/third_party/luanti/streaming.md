# 区块请求、后台工作与卸载

[第三方源码索引](../README.md) · [Luanti 导读](README.md) · [移植清单](migration.md)

## 两名玩家同时走向未加载区块

甲乙的连接都选中 K。请求方只知道“需要 K”，此刻 K 可能已在内存、正在读取、尚未生成，或只能读盘而不允许生成。

| 顺序 | 上游行为 | 复用时容易遗漏的条件 |
| --- | --- | --- |
| 1 | [连接提交请求](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/server/clientiface.cpp#L364)，队列已满时停止本轮继续加入 | 限制整轮请求，避免移动过快时无限积压 |
| 2 | [入队入口](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/emerge.cpp#L293)持队列锁。[队列数据](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/emerge.cpp#L377)先检查总量与调用方限制，再尝试按块位置插入 | 只有通过限制且仍在队列中的同位置请求才合并。已有项可以追加回调并合并标志 |
| 3 | [取出队列记录](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/emerge.cpp#L418)后进入[处理循环](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/emerge.cpp#L703) | 等待队列中的去重不代表所有运行中任务只有一份 |
| 4 | [检查内存](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/emerge.cpp#L547)，需要时在[数据库锁范围](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/emerge.cpp#L719)读取，随后再次检查 | 如果别人已经加载或修改了块，迟到的盘上内容不能覆盖内存版本 |
| 5 | 允许生成时由 [initBlockMake](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/servermap.cpp#L201)登记整个生成区域，随后[执行生成和脚本](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/emerge.cpp#L733) | 两个不同位置也可能落到同一生成区域。失败时释放生成占用 |
| 6 | [finishGen](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/emerge.cpp#L593)在环境锁下处理结果，再[通知请求完成](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/emerge.cpp#L767) | 调用方还需确认原世界、观察者和请求是否有效 |

## 移植后的最小状态

建议以“世界实例代次 + 块坐标”标识一次加载范围，记录等待者、是否允许生成及输入修订号。请求入队、任务在执行和结果可使用分别记录。甲离开只移除甲的需求，乙仍等待时不要取消共享任务。若甲乙拥有不同的生成权限，先由游戏判定能否生成，再向任务系统交付授权后的范围。

[活动区更新](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/serverenvironment.cpp#L912)与[缓存清理](https://github.com/luanti-org/luanti/blob/b9f2853b39cef24b8c10b419a831c2819728486d/src/map.cpp#L296)应分开。离开活动范围可以暂停模拟，是否释放内存还取决于引用、闲置、容量和[保存结果](persistence.md)。小地图可以从同步读取开始，不提前引入线程池。

## 验收与成本

1. 两人请求同一位置，检查重复通知、队列受限和一人离开的结果。再让两个不同位置落入同一生成范围。
2. 后台读盘期间将内存块改成新修订，读盘返回后仍应看到新值。卸载并重建同坐标世界后，旧结果必须被丢弃。
3. 模拟脚本异常与存储失败，生成占用可释放，需保存的数据仍有恢复途径。
4. 记录首次可见耗时、队列峰值、重复生成次数、内存峰值以及环境锁等待。吞吐增加而交互停顿变长时，要单独检查主线程合并成本。
