#pragma once
#include <gametools/building/socket.hpp>

namespace gametools::building {

struct OrientedTemplate {
    std::uint64_t template_id;
    std::uint32_t orientation;
    std::span<const Socket> sockets; // position 为预旋转偏移，key.instance 使用拟建实例号。
};

struct SnapPose {
    std::uint64_t template_id;
    std::uint32_t orientation;
    GridPoint origin;
    std::vector<SocketPair> pairs; // a 为拟建端点，b 为附近端点。
    bool operator==(const SnapPose&) const = default;
};

struct PoseResult {
    SocketStatus status;
    std::vector<SnapPose> poses{};
    bool operator==(const PoseResult&) const = default;
};

// 一个模板的所有朝向使用同一实例号。槽位、米制换算及 B1 候选 ID 交给调用方。
[[nodiscard]] PoseResult generate_poses(std::span<const OrientedTemplate> templates,
                                        std::span<const Socket> nearby);

} // namespace gametools::building
