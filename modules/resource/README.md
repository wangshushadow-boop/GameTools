# 有限资源点

[GameTools](../../README.md) · [接口](include/gametools/resource/harvest.hpp) · [单测](tests/harvest_test.cpp) · [示例](../../examples/resource_harvest.cpp)

链接 `GameTools::Resource`。`plan_harvest` 按申请量和剩余量中较小者计算采集份数，再乘以每份产量。申请量和每份产量必须为正，剩余量与背包可用容量非负。产量超过 32 位有符号整数上限、容量放不下全部产物或点位已空时均不消耗资源。只有成功采空点位才报告 `depleted_now`。

`check_respawn` 使用同一仿真时间轴上的非负毫秒值。点位容量为正，余量在零与上限之间。空点从耗尽时刻起经过完整等待期即可恢复一次，零等待允许立即恢复。非空点保持原值。两项计算均为常数时间，无堆分配。

调用方统一提交采集和入包，记录耗尽时刻，并在刷新时变更点位代次，防止旧请求消耗新资源。
