#pragma once
#include <gametools/building/anchors.hpp>
#include <cstddef>
#include <optional>

namespace gametools::building {

// 所有长度用调用方的同一局部单位。四元数按 x、y、z、w 排列，输入须为单位旋转。
using LocalRotation = std::array<double, 4>;

struct RigidPose {
    LocalPoint center{};
    LocalRotation rotation{0, 0, 0, 1};
};

struct LocalBox {
    LocalPoint center, half;
};

// 投影到互不重叠的余盒在命中处的真实外露面。side 为局部 ±1、±2、±3，内部拼缝不提供接点。
[[nodiscard]] std::optional<LocalPoint> exposed_face_point(
    std::span<const LocalBox> regions, LocalPoint hit, int side, double tolerance) noexcept;

struct PoseMember {
    RigidPose pose;
    LocalPoint half;       // 局部盒半尺寸，格点沿局部 Z 排列。
    double start{};        // 截短件沿原料轴保留的起点，决定侧面网格相位。
    std::uint64_t kind{};  // 材质、接口等属性不同的成员须使用不同标识。
    bool directed{};       // 首尾有别，不能反转局部 Z。
    // 空视图表示完整毛坯。加工后格点相位不变，实体投影和接触只取剩余的局部盒。
    std::span<const LocalBox> regions{};
};

// 把基准系的局部 Z 以最短弧转到单位法线，保留切面朝向。反向时绕基准 X 翻转。
[[nodiscard]] std::optional<LocalRotation> surface_frame(LocalPoint up,
                                                        LocalRotation reference = {0,0,0,1}) noexcept;

// 取过长轴的竖直平面的水平法线。长轴竖直时按首次翻转方向选轴，连续调角复用返回值。
[[nodiscard]] LocalPoint tilt_axis(LocalRotation rotation, bool prefer_y) noexcept;

// order 是 24 个正交朝向编号的排列。每组等价姿态只置首次出现的编号位，非法或空输入返回 0。
[[nodiscard]] std::uint32_t distinct_poses(std::span<const PoseMember> members,
                                           std::span<const std::uint8_t> order, double tolerance);

// 先在原稿内按需镜像，再对所有成员使用相同的刚体变换。
[[nodiscard]] std::optional<RigidPose> transform_pose(const RigidPose& member, const RigidPose& frame,
                                                       bool mirror_y = false) noexcept;

struct MountFace {
    RigidPose host;
    LocalPoint half;
    int side;         // ±1、±2、±3 为宿主局部 X、Y、Z 的正负面。
    LocalPoint hit;   // 宿主局部命中点。
    LocalPoint seat;  // 未提供候选时使用的固定接点，由调用方排除钻损等无效区域。
    // 完整格列与钻损后剩余接点二选一，均为宿主局部坐标。格列与待放件共用格距。
    const AnchorRow* row{};
    std::span<const LocalPoint> seats{};
    // 命中点所在方向还有连续表面时，跨接缝保持跟随，不向本件边缘加速。
    std::array<bool,3> joined{};
};

struct FaceAlignment {
    double pitch;
    double snap_radius;       // 自动居中、齐边和端点的吸引半径，手调时为实际接点的吸引半径。
    double tolerance;         // 共面判定的长度容差。
    double grid_epsilon;      // 截短时格心到截面的最小距离。
    double score_epsilon{};   // 距离平方差在此范围内时按鼠标位置打破平局。
    LocalRotation rotation{0,0,0,1}; // 已作用于整个待放组的旋转。
    std::optional<LocalPoint> grip{}; // 旋转前组包围盒内的归一化抓点，留空自动跟随光标。
};

struct Grip {
    LocalPoint point; // 实际选中的合法接点，各轴相对于盒心归一化至 [-1,1]。
    LocalPoint half;  // 旋转前组包围盒半尺寸。
};

struct FaceMatch {
    LocalPoint offset, seat; // 整组平移、宿主局部接点。
    Grip grip;
    std::optional<LocalPoint> anchor{}; // 最近的可拼接格心，和 grip.point 使用相同的归一化坐标。
};

inline constexpr std::size_t max_face_matches = 5;

// 按面内对齐误差、光标距离、接点距离依次择优。首项与 align_face 一致。
// 自动时最多返回五个不同平移，邻位限于首选的一格对角线加容差内。
// 手调固定宿主接点，沿最外层实体面连续移动，靠近有效格心时吸附。斜接限于可搭接格列。
// 返回实际写入数，失败时返回零且不改写 out。占位与支撑由调用方按序核对。
[[nodiscard]] std::size_t face_matches(std::span<const PoseMember> members, const MountFace& face,
                                       FaceAlignment settings, std::span<FaceMatch> out) noexcept;

// 超过此距离才可能向边缘展开，调用方可据此跳过接缝查询。
[[nodiscard]] inline double slide_start(double host_half, double pitch) noexcept {
    return host_half * (host_half <= pitch*.5 ? .4 : .5);
}

// delta 是待放组的期望位移，与单位法线 normal 均在组局部空间。无效输入保留原抓点。
[[nodiscard]] LocalPoint slide_grip(Grip grip, LocalPoint delta, LocalPoint normal) noexcept;

// 保持成员姿态，仅求统一平移。自动时让整体跟随光标，指定抓点时以该点贴合宿主接点。
// 成功时可取回宿主局部接点和待放组局部抓点，失败不修改输出。
[[nodiscard]] std::optional<LocalPoint> align_face(std::span<const PoseMember> members,
                                                   const MountFace& face, FaceAlignment settings,
                                                   LocalPoint* matched_seat = nullptr,
                                                   Grip* matched_grip = nullptr) noexcept;

struct GroundGrip {
    std::size_t member; // 地脚基准始终按自动抓取选定，手调经过接缝不切换基准。
    LocalPoint offset; // 实际抓点相对地脚基准成员中心的切向偏移。
    Grip grip;
};

// 在最低一层实体上选择支撑点。手动抓点可沿同高实体移动，保留自动模式的地脚基准。
[[nodiscard]] std::optional<GroundGrip> ground_grip(std::span<const PoseMember> members,
                                                    LocalPoint normal, double tolerance,
                                                    LocalRotation rotation,
                                                    std::optional<LocalPoint> grip = {}) noexcept;

} // namespace gametools::building
