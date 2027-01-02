#pragma once
/// \file Circuit.h
/// \brief The schematic as a pure data model: blocks plus point-to-point wires.
/// \ingroup core
///
/// It knows nothing about Qt widgets, so it can be tested and simulated
/// without a GUI.
///
/// Topology rules (enforced by canJoin):
///   * a wire goes from an output port to an input port of two different blocks;
///   * an input port accepts at most one wire;
///   * an output port may feed several wires (ideal, lossless junction);
///   * the two ports of a network or noise figure analyzer measure, so each of them can also be wired to a port
///     of its own side (output to output, input to input), with one wire. No signal flows there.
/// In a circuit-level schematic the wires join pins without direction, so any pins of two
/// different blocks can be connected, with any number of wires per pin (canJoin).

#include <memory>
#include <set>
#include <vector>

#include <QJsonObject>
#include <QPointF>
#include <QString>

#include "core/Block.h"

namespace rf {

/// \brief One port (pin) of a block.
struct Pin {
    int block = 0;
    bool isOutput = false;
    int index = 0;
    bool operator==(const Pin& o) const { return block == o.block && isOutput == o.isOutput && index == o.index; }
};

/// \brief One wire. It goes from an output to an input port, except in circuit-level schematics
/// and at a network or noise figure analyzer, where the two flags tell the side of each pin.
struct Connection {
    int id = 0;
    int fromBlock = 0;  ///< Block whose output drives the wire.
    int fromPort = 0;   ///< Output port index on that block.
    int toBlock = 0;    ///< Block whose input receives it.
    int toPort = 0;     ///< Input port index on that block.
    bool fromIsInput = false;  ///< `fromPort` counts the inputs.
    bool toIsOutput = false;   ///< `toPort` counts the outputs.

    Pin start() const { return {fromBlock, !fromIsInput, fromPort}; }
    Pin end() const { return {toBlock, toIsOutput, toPort}; }
    /// Whether the wire carries a signal from an output to an input.
    bool isSignal() const { return !fromIsInput && !toIsOutput; }
};

/// \brief Blocks and wires of one schematic (pure data model).
class Circuit {
public:
    /// Creates an empty circuit.
    Circuit() = default;

    CellLevel level() const { return level_; }
    /// Set it while the circuit is empty.
    void setLevel(CellLevel level) { level_ = level; }
    /// \brief Bandwidth in which the sources of a system-level circuit are generated (see Simulator.h).
    /// 0: automatic, each source has its own window.
    double simulatedBandwidthHz() const { return simulatedBandwidthHz_; }
    void setSimulatedBandwidthHz(double bandwidth) { simulatedBandwidthHz_ = bandwidth; }
    /// \brief The cells that blocks of this circuit can refer to; must outlive the circuit.
    void setCellLibrary(const CellLibrary* library) { library_ = library; }

    /// \brief Creates a block of the given type. Returns nullptr for unknown types
    /// and for types that belong to the other level.
    Block* addBlock(const QString& typeName, const QPointF& position);
    /// \brief Removes a block and every wire attached to it.
    void removeBlock(int blockId);

    bool canConnect(int fromBlock, int fromPort, int toBlock, int toPort) const;
    /// \brief Connects two ports. Returns nullptr if canConnect() is false.
    const Connection* connect(int fromBlock, int fromPort, int toBlock, int toPort);
    /// \brief Convenience: output 0 of `fromBlock` to the first free input of `toBlock`.
    const Connection* connect(int fromBlock, int toBlock);
    bool canConnect(int fromBlock, int toBlock) const;
    bool canJoin(const Pin& a, const Pin& b) const;
    /// \brief Wires two pins, given in any order. Returns nullptr if canJoin() is false.
    const Connection* join(const Pin& a, const Pin& b);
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
    /// \brief A copy that uses the same circuit-level cells.
    std::unique_ptr<Circuit> clone() const;
    /// \brief The given blocks and the wires between them, in the format of toJson().
    QJsonObject toJson(const std::set<int>& blockIds) const;
    /// \brief Adds copies of the blocks and wires of toJson(), moved by `offset`. The copies get new ids,
    /// and a number after their name if it is taken. Blocks of the other level are left out.
    /// \return The ids of the new blocks.
    std::vector<int> insertCopies(const QJsonObject& json, const QPointF& offset);

private:
    /// Name, rotation and parameters of a block.
    static void readBlock(Block& block, const QJsonObject& json);
    Block* insertBlock(const QString& typeName, int id, const QPointF& position);
    int firstFreeInput(int blockId) const;
    bool pinExists(const Pin& pin) const;
    bool isUsed(const Pin& pin) const;

    std::vector<std::unique_ptr<Block>> blocks_;
    std::vector<Connection> connections_;
    CellLevel level_ = CellLevel::System;
    double simulatedBandwidthHz_ = 0.0;
    const CellLibrary* library_ = nullptr;
    int nextBlockId_ = 1;
    int nextConnectionId_ = 1;
};

}  // namespace rf
