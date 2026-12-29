#pragma once
#include <gametools/building/placement.hpp>
#include <optional>

namespace gametools::building {

// reference_depth 处的进入、退出半径。近处保留最小操作空间，远处限制搜索宽度。
struct SnapWindow {
    double enter, exit, reference_depth, max_scale;
    [[nodiscard]] double radius(double depth, bool retained) const noexcept;
    // 从侧面移向端面。以末格中心和端面的中点为切换线，回退仍能选中末格。
    [[nodiscard]] bool at_edge(double gap, double last, bool retained) const noexcept;
};

struct EndProjection {
    double score;       // 到端面投影的角距离正切，越小越优先。
    double depth;       // 端心沿视线的深度。
    LocalPoint point;   // 端面上离准星最近的点，用于首击复核。
};

// 在构件局部空间投影 ±Z 端面。aim 为单位向量，只有上次选中的同一端可用退出半径。
[[nodiscard]] std::optional<EndProjection> project_end(
    LocalPoint eye, LocalPoint aim, LocalPoint half, int sign, SnapWindow window, bool retained) noexcept;

// 两条射线使用同一局部坐标系，原点为首件吸附后的命中点。视点可不同，方向须为单位向量。
struct DragRay {
    LocalPoint eye, aim;

    // 原点在射线上的垂足。吸附偏移不会计入拖动距离。
    [[nodiscard]] LocalPoint focus() const noexcept;
};

// 以连续终点为基准续拖。to_end 从当前视点指向终点，shift 为该深度上的屏幕位移向量，
// 两者与锁定的线方向或面法向同坐标系。未锁定时 axis 为零，视角退化时不产生新射线。
[[nodiscard]] std::optional<LocalPoint> drag_aim(LocalPoint to_end, LocalPoint shift,
                                                 LocalPoint axis, bool line) noexcept;

enum class DragStatus { Ready, Miss, TooFar, Invalid };

struct DragProjection {
    DragStatus status;
    LocalPoint delta{};     // 相对起点的连续偏移，调用方再按构件尺寸取整。
    int normal_axis = -1;   // 阵列层轴，正负方向由起始视线决定。
    int locked_axis = -1;   // 线的方向轴或面的法向轴，尚未拖动时为 -1。
};

// 轴编号为 0、1、2。首次传 -1 自动选轴，之后传回 locked_axis，退化时拒绝换轴。
[[nodiscard]] DragProjection project_drag(DragRay start, DragRay end, int contact_axis, bool line,
                                           double max_distance, int locked_axis = -1) noexcept;

} // namespace gametools::building
