#pragma once
#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdlib>
#include <new>

// 仅供独立计时程序使用。每个可执行文件仅在 main 所在的编译单元包含本头文件，
// 避免重复定义全局分配函数。只统计当前线程普通 operator new 的分配。
namespace benchmark {
constexpr int warmup = 32;
constexpr int samples = 501;

struct Measurement {
    double median_us;
    double p95_us;
    std::size_t allocations;
    std::size_t temporary;
};

namespace detail {
thread_local bool tracking = false;
thread_local std::size_t allocations = 0;
thread_local std::size_t frees = 0;
}
} // namespace benchmark

void* operator new(std::size_t size) {
    void* p = std::malloc(size ? size : 1);
    if (!p) throw std::bad_alloc();
    if (benchmark::detail::tracking) ++benchmark::detail::allocations;
    return p;
}

void operator delete(void* p) noexcept {
    if (p && benchmark::detail::tracking) ++benchmark::detail::frees;
    std::free(p);
}

void operator delete(void* p, std::size_t) noexcept { ::operator delete(p); }

namespace benchmark {

// 每轮只计 run 和结果构造。重置输入、核对结果、销毁结果都在计时区间外。
// 返回非零值表示预热、分配探测或计时阶段校验失败。
template<class Run, class Check, class Reset = void (*)()>
[[nodiscard]] int measure(Measurement& out, Run run, Check check, Reset reset = [] {}) {
    using Clock = std::chrono::steady_clock;
    for (int i = 0; i < warmup; ++i) {
        reset();
        if (!check(run())) return 1;
    }
    {
        reset();
        detail::allocations = detail::frees = 0;
        detail::tracking = true;
        const auto result = run();
        detail::tracking = false;
        // 返回结果仍存活，此时已经释放的部分是临时分配。
        out.allocations = detail::allocations;
        out.temporary = detail::frees;
        if (!check(result)) return 2;
    }
    std::array<double, samples> elapsed{};
    for (auto& us : elapsed) {
        reset();
        const auto start = Clock::now();
        const auto result = run();
        const auto stop = Clock::now();
        if (!check(result)) return 3;
        us = std::chrono::duration<double, std::micro>(stop - start).count();
    }
    std::sort(elapsed.begin(), elapsed.end());
    out.median_us = elapsed[samples / 2];
    out.p95_us = elapsed[(95 * samples + 99) / 100 - 1];
    return 0;
}

} // namespace benchmark
