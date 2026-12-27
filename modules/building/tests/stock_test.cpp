#include <gametools/building/stock.hpp>
#include <array>
#include <cstdio>
#include <limits>

using namespace gametools::building;

int main() {
    int failures = 0;
    const auto check = [&](bool ok, int line) {
        if (!ok) { std::fprintf(stderr, "stock_test.cpp:%d\n", line); ++failures; }
    };
    using Counts = std::array<std::int32_t, 4>;
    constexpr Counts lengths{1, 5, 10, 20};
    std::array<std::int32_t, 8> counts{3, 2, 1, 1, 0, 0, 0, 2};
    const auto before = counts;
    const StockView stock{lengths, counts};
    check(choose_stock(stock, {0, 8}) == 2 && choose_stock(stock, {0, 8, 3}) == 3, __LINE__);
    check(!choose_stock(stock, {1, 8, 2}) && !choose_stock(stock, {0, 21}), __LINE__);

    Counts used{};
    const auto span = [&](StockNeed need, int max, Counts expected, int line) {
        check(plan_stock_span(stock, need, max, used) && used == expected && counts == before, line);
    };
    // 整根优先于无损拼接。必须拼接时优先无损，件数受限时允许多余料。
    span({0, 15}, 2, {0, 0, 0, 1}, __LINE__);
    span({0, 30}, 3, {0, 0, 1, 1}, __LINE__);
    span({0, 22}, 3, {2, 0, 0, 1}, __LINE__);
    span({0, 22}, 2, {0, 1, 0, 1}, __LINE__);
    span({1, 25}, 2, {0, 0, 0, 2}, __LINE__);
    span({0, 6, 1}, 2, {0, 2, 0, 0}, __LINE__);
    // 20+10 与 20+5+5 同损耗，少一条接缝。
    span({0, 29}, 4, {0, 0, 1, 1}, __LINE__);

    const auto reject = [&](StockView view, StockNeed need, int max, int line) {
        const auto original = used;
        check(!plan_stock_span(view, need, max, used) && used == original, line);
    };
    reject(stock, {0, 21, 3}, 2, __LINE__);
    reject(stock, {0, 44}, 99, __LINE__);
    reject(stock, {0, 22}, 1, __LINE__);
    reject(stock, {0, 20}, 0, __LINE__);
    reject(stock, {0, 0}, 2, __LINE__);
    reject(stock, {-1, 1}, 2, __LINE__);
    reject(stock, {2, 1}, 2, __LINE__);
    reject(stock, {0, 1, 4}, 2, __LINE__);
    reject(stock, {0, 1, -2}, 2, __LINE__);
    reject({}, {0, 1}, 2, __LINE__);
    reject({lengths, stock.counts.first(7)}, {0, 1}, 2, __LINE__);
    for (const Counts bad : {Counts{0, 1, 5, 10}, Counts{1, 5, 5, 20}, Counts{1, 5, 11, 20}})
        reject({bad, counts}, {0, 1}, 2, __LINE__);
    const Counts invalid{1, 1, -1, 0};
    reject({lengths, invalid}, {0, 1}, 2, __LINE__);
    const auto prior = used;
    check(!plan_stock_span(stock, {0, 1}, 2, std::span{used}.first(3)) && used == prior, __LINE__);

    // 两根总长超过 32 位，仍能分别表示需求和用量。
    constexpr auto max = std::numeric_limits<std::int32_t>::max();
    constexpr std::int32_t large[]{max - 1}, supply[]{2};
    std::int32_t quantity[1]{};
    check(plan_stock_span({large, supply}, {0, max}, 2, quantity) && quantity[0] == 2, __LINE__);

    const StockNeed needs[]{{0, 8}, {1, 6}, {0, 10}};
    const StockNeed shortage[]{{0, 8}, {0, 10, 2}};
    // 拖建中同一份库存可重复试算，前一次缺料不影响下一组。
    std::array<std::int32_t, 3> choices{};
    std::array<std::int32_t, 8> remaining{};
    check(!plan_stock_group(stock, {}, {}, remaining) && counts == before, __LINE__);
    check(!plan_stock_group(stock, shortage, std::span{choices}.first(2), remaining) &&
          !plan_stock_group(stock, needs, std::span{choices}.first(2), remaining) &&
          !plan_stock_group(stock, needs, choices, std::span{remaining}.first(7)) && counts == before, __LINE__);
    check(plan_stock_group(stock, needs, choices, remaining) && counts == before &&
          choices == decltype(choices){2, 3, 3} && remaining == decltype(remaining){3, 2, 0, 0, 0, 0, 0, 1}, __LINE__);
    return failures ? 1 : 0;
}
