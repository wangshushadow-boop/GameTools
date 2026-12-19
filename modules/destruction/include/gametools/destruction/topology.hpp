#pragma once
#include <gametools/destruction/support.hpp>
#include <cstddef>
#include <optional>

namespace gametools::destruction {

// 可供多次查询复用。并发查询同一拓扑时每个线程使用独立工作区。
class SupportWorkspace {
public:
    [[nodiscard]] std::size_t reserved_bytes() const noexcept;

private:
    friend class SupportTopology;
    std::vector<unsigned char> cut_, visited_;
    std::vector<std::size_t> queue_;
};

// 一张完整无向图的只读索引。节点或连接集合及端点变化时由调用方换版本并重建。
class SupportTopology {
public:
    [[nodiscard]] static std::optional<SupportTopology> build(
        std::uint64_t version, std::span<const NodeId> nodes, std::span<const Connection> connections);

    [[nodiscard]] SupportResult analyze(std::uint64_t version, std::span<const NodeId> anchors,
                                        std::span<const ConnectionId> broken, SupportWorkspace& workspace) const;
    [[nodiscard]] std::size_t reserved_bytes() const noexcept;

private:
    explicit SupportTopology(std::uint64_t version) : version_(version) {}
    struct Arc { std::size_t to, edge; };
    std::uint64_t version_;
    std::vector<NodeId> ids_;
    std::vector<ConnectionId> edges_;
    std::vector<std::size_t> offsets_;
    std::vector<Arc> neighbors_;
};

} // namespace gametools::destruction
