#pragma once
/// \file Circuit.h
/// \brief The schematic as a pure data model: blocks plus point-to-point wires.
/// \ingroup core
///
/// It knows nothing about Qt widgets, so it can be tested and simulated
/// without a GUI.
///
/// Topology rules (enforced by canConnect):
///   * a wire goes from an output port to an input port of two different blocks;
///   * an input port accepts at most one wire;
///   * an output port may feed several wires (ideal, lossless junction).

#include <memory>
#include <vector>

#include <QJsonObject>
#include <QPointF>
#include <QString>

#include "core/Block.h"

namespace rf {

/// \brief One wire between an output port and an input port.
struct Connection {
    int id = 0;
    int fromBlock = 0;  ///< Block whose output drives the wire.
    int fromPort = 0;   ///< Output port index on that block.
    int toBlock = 0;    ///< Block whose input receives it.
    int toPort = 0;     ///< Input port index on that block.
};

/// \brief Blocks and wires of one schematic (pure data model).
class Circuit {
public:
    /// Creates an empty circuit.
    Circuit() = default;

    /// \brief Creates a block of the given type. Returns nullptr for unknown types.
    Block* addBlock(const QString& typeName, const QPointF& position);
    /// \brief Removes a block and every wire attached to it.
    void removeBlock(int blockId);

    bool canConnect(int fromBlock, int fromPort, int toBlock, int toPort) const;
    /// \brief Connects two ports. Returns nullptr if canConnect() is false.
    const Connection* connect(int fromBlock, int fromPort, int toBlock, int toPort);
    /// \brief Convenience: output 0 of `fromBlock` to the first free input of `toBlock`.
    const Connection* connect(int fromBlock, int toBlock);
    bool canConnect(int fromBlock, int toBlock) const;
    /// Removes one wire.
    void removeConnection(int connectionId);
    /// \brief Removes wires attached to ports that no longer exist (after a
    /// parameter such as the splitter's "ways" changed). Returns their ids.
    std::vector<int> pruneConnections();

    /// The block with this id, or nullptr.
    Block* block(int id) const;
    /// All blocks in creation order.
    const std::vector<std::unique_ptr<Block>>& blocks() const { return blocks_; }
    /// All wires.
    const std::vector<Connection>& connections() const { return connections_; }
    /// Removes all blocks and wires and resets the id counters.
    void clear();

    // ---- Persistence -----------------------------------------------------
    QJsonObject toJson() const;
    /// \brief Replaces the content. On failure the circuit is left empty.
    bool fromJson(const QJsonObject& root, QString* error);

private:
    Block* insertBlock(const QString& typeName, int id, const QPointF& position);
    int firstFreeInput(int blockId) const;

    std::vector<std::unique_ptr<Block>> blocks_;
    std::vector<Connection> connections_;
    int nextBlockId_ = 1;
    int nextConnectionId_ = 1;
};

}  // namespace rf
