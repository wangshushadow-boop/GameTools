#pragma once
#include <gametools/building/placement.hpp>
#include <cstddef>
#include <optional>

namespace gametools::building {

// 所有长度用调用方的同一局部单位。四元数按 x、y、z、w 排列，输入须为单位旋转。
using LocalRotation = std::array<double, 4>;

struct RigidPose {
    LocalPoint center{};
    LocalRotation rotation{0, 0, 0, 1};
};

struct PoseMember {
    RigidPose pose;
    LocalPoint half;       // 局部盒半尺寸，格点沿局部 Z 排列。
    double start{};        // 截短件沿原料轴保留的起点，决定侧面网格相位。
    std::uint64_t kind{};  // 材质、接口等属性不同的成员须使用不同标识。
    bool directed{};       // 首尾有别，不能反转局部 Z。
};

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
    LocalPoint seat;  // 宿主局部有效接点，由调用方排除钻损等无效区域。
};

struct FaceAlignment {
    double pitch;
    double snap_radius;       // 居中、齐边和端点的吸引半径。
    double tolerance;         // 共面判定的长度容差。
    double grid_epsilon;      // 截短时格心到截面的最小距离。
    bool first_anchor = false;
    double score_epsilon{};   // 距离平方差在此范围内时保留先遇到的接点。
};

// 成员已经旋转到与宿主相同的坐标系。返回应用于每个成员中心的统一平移量。
[[nodiscard]] std::optional<LocalPoint> align_face(std::span<const PoseMember> members,
                                                   const MountFace& face, FaceAlignment settings) noexcept;

// 求离支撑面最近的成员，同高时优先选靠近组合中心的实体。法线指向面外。
[[nodiscard]] std::optional<std::size_t> support_member(std::span<const PoseMember> members,
                                                       LocalPoint normal, double tolerance) noexcept;

} // namespace gametools::building
