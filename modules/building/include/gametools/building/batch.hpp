#pragma once
#include <gametools/building/placement.hpp>
#include <gametools/building/socket.hpp>

namespace gametools::building {

struct BatchPart {
    std::uint64_t local_id;
    std::vector<SlotId> slots;
    std::vector<Socket> sockets; // 已定位，key.instance 等于 local_id。
    bool anchored = false;
    bool operator==(const BatchPart&) const = default;
};

enum class EndpointSpace { Local, World };

struct BatchEndpoint {
    EndpointSpace space;
    SocketKey key;
    auto operator<=>(const BatchEndpoint&) const = default;
};

struct BatchJoint {
    std::uint64_t id;
    BatchEndpoint a, b;
    auto operator<=>(const BatchJoint&) const = default;
};

enum class BatchStatus { Success, InvalidInput, MissingReference, Occupied, Incompatible, Capacity };

struct BatchPlan {
    BatchStatus status;
    std::vector<BatchPart> parts{};
    std::vector<BatchJoint> joints{};
    bool operator==(const BatchPlan&) const = default;
};

// 仅做空间、配对与容量校验。调用方在暂存图上复核整批支撑、负载和材料。
[[nodiscard]] BatchPlan plan_batch(std::span<const BatchPart> parts, std::span<const BatchJoint> joints,
                                   std::span<const Socket> world, std::span<const SlotId> occupied);

} // namespace gametools::building
