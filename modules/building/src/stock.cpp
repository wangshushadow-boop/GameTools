#include <gametools/building/stock.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

namespace gametools::building {
namespace {
using Count = std::int32_t;

bool valid(StockView stock) noexcept {
    if (stock.lengths.empty() || stock.counts.empty() || stock.counts.size() % stock.lengths.size()) return false;
    Count previous = 0;
    for (const auto length : stock.lengths) {
        if (length <= previous || (previous && length % previous)) return false;
        previous = length;
    }
    return std::ranges::none_of(stock.counts, [](Count n) { return n < 0; });
}

std::span<const Count> row(StockView stock, StockNeed need) noexcept {
    const auto width = stock.lengths.size();
    if (need.length <= 0 || need.material < 0 || std::size_t(need.material) >= stock.counts.size() / width ||
        need.lock < -1 || need.lock >= Count(width)) return {};
    return stock.counts.subspan(need.material * width, width);
}

std::optional<Count> shortest(StockView stock, StockNeed need, std::span<const Count> counts) noexcept {
    for (Count i = 0; i < Count(counts.size()); ++i)
        if ((need.lock == -1 || need.lock == i) && counts[i] && stock.lengths[i] >= need.length) return i;
    return std::nullopt;
}
} // namespace

std::optional<Count> choose_stock(StockView stock, StockNeed need) noexcept {
    if (!valid(stock)) return std::nullopt;
    return shortest(stock, need, row(stock, need));
}

bool plan_stock_span(StockView stock, StockNeed need, Count max_pieces, std::span<Count> used) noexcept {
    if (max_pieces <= 0 || used.size() != stock.lengths.size() || !valid(stock)) return false;
    const auto counts = row(stock, need);
    if (counts.empty()) return false;
    if (const auto one = shortest(stock, need, counts)) {
        std::ranges::fill(used, 0);
        used[*one] = 1;
        return true;
    }

    // 每档至少翻倍，正的 32 位长度至多 31 档。整倍数保证相同总长下优先长料不会多用件数。
    std::array<Count, std::numeric_limits<Count>::digits> selected{};
    Count left = need.length;
    Count round_up = -1;
    Count waste = std::numeric_limits<Count>::max();
    for (Count i = Count(counts.size()) - 1; i >= 0 && left && max_pieces; --i) {
        if (need.lock != -1 && need.lock != i) continue;
        const auto length = stock.lengths[i];
        selected[i] = std::min({counts[i], left / length, max_pieces});
        left -= selected[i] * length;
        max_pieces -= selected[i];
        // 多取一根即可覆盖余长时记下该档。损耗相同时保留接缝更少的长料方案。
        if (max_pieces && counts[i] > selected[i] && length - left < waste) {
            round_up = i;
            waste = length - left;
        }
    }
    if (left) {
        if (round_up < 0) return false;
        std::fill_n(selected.begin(), round_up, 0);
        ++selected[round_up];
    }
    std::copy_n(selected.begin(), used.size(), used.begin());
    return true;
}

std::optional<SpanInterval> SpanLayout::segment(std::size_t index) const noexcept {
    if (!std::isfinite(length) || length <= 0 || index > seams.size()) return std::nullopt;
    const double start = index ? seams[index - 1] : 0;
    const double end = index < seams.size() ? seams[index] : length;
    if (!std::isfinite(start) || !std::isfinite(end) || start >= end ||
        (index && start <= 0) || (index < seams.size() && end >= length)) return std::nullopt;
    return SpanInterval{start, end};
}

std::optional<SpanInterval> SpanLayout::seam_range(std::size_t index, double min_length,
                                                  double max_length) const noexcept {
    if (index >= seams.size() || !std::isfinite(min_length) || !std::isfinite(max_length) ||
        min_length <= 0 || min_length > max_length) return std::nullopt;
    const auto left = segment(index);
    const auto right = segment(index + 1);
    if (!left || !right) return std::nullopt;
    const double a = left->start, b = right->end, current = seams[index];
    // 只给已有的短余段放宽下限。两侧都必须能用一根材料覆盖。
    double low = std::max(std::min(a + min_length, current), b - max_length);
    double high = std::min(std::max(b - min_length, current), a + max_length);
    // 反算段长，若边界舍入到了相邻端点或界外，就向区间内移一个可表示值。
    if ((low < current && low - a < min_length) || b - low > max_length)
        low = std::nextafter(low, b);
    if ((high > current && b - high < min_length) || high - a > max_length)
        high = std::nextafter(high, a);
    if (low > high) return std::nullopt;
    return SpanInterval{low, high};
}

std::optional<double> SpanInterval::snap(double position, double pitch, double tolerance) const noexcept {
    if (!std::isfinite(start) || !std::isfinite(end) || start > end || !std::isfinite(position) ||
        !std::isfinite(pitch) || pitch <= 0 || !std::isfinite(tolerance) || tolerance < 0) return std::nullopt;
    const double nearest = std::floor((position + pitch * .5) / pitch) * pitch;
    return std::clamp(std::abs(nearest - position) <= tolerance ? nearest : position, start, end);
}

bool plan_stock_group(StockView stock, std::span<const StockNeed> needs,
                      std::span<Count> choices, std::span<Count> remaining) noexcept {
    if (needs.empty() || choices.size() != needs.size() || remaining.size() != stock.counts.size() ||
        !valid(stock)) return false;
    std::ranges::copy(stock.counts, remaining.begin());
    stock.counts = remaining;
    for (std::size_t i = 0; i < needs.size(); ++i) {
        const auto need = needs[i];
        const auto choice = shortest(stock, need, row(stock, need));
        if (!choice) return false;
        choices[i] = *choice;
        --remaining[need.material * stock.lengths.size() + *choice];
    }
    return true;
}

} // namespace gametools::building
