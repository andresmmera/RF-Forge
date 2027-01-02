#include "core/Circuit.h"

#include <algorithm>
#include <map>
#include <utility>

#include <QJsonArray>
#include <QRegularExpression>

#include "core/BlockFactory.h"

namespace rf {

Block* Circuit::insertBlock(const QString& typeName, int id, const QPointF& position) {
    std::unique_ptr<Block> block = BlockFactory::create(typeName, id);
    if (!block || block->level() != level_) return nullptr;
    block->setCellLibrary(library_);
    block->setPosition(position);
    blocks_.push_back(std::move(block));
    nextBlockId_ = std::max(nextBlockId_, id + 1);
    return blocks_.back().get();
}

Block* Circuit::addBlock(const QString& typeName, const QPointF& position) {
    return insertBlock(typeName, nextBlockId_, position);
}

void Circuit::removeBlock(int blockId) {
    connections_.erase(std::remove_if(connections_.begin(), connections_.end(),
                                      [&](const Connection& c) {
                                          return c.fromBlock == blockId || c.toBlock == blockId;
                                      }),
                       connections_.end());
    blocks_.erase(std::remove_if(blocks_.begin(), blocks_.end(),
                                 [&](const std::unique_ptr<Block>& b) { return b->id() == blockId; }),
                  blocks_.end());
}

bool Circuit::canConnect(int fromBlock, int fromPort, int toBlock, int toPort) const {
    return level_ == CellLevel::System && canJoin({fromBlock, true, fromPort}, {toBlock, false, toPort});
}

int Circuit::firstFreeInput(int blockId) const {
    const Block* b = block(blockId);
    if (!b) return -1;
    for (int port = 0; port < b->inputCount(); ++port) {
        if (!isUsed({blockId, false, port})) return port;
    }
    return -1;
}

bool Circuit::canConnect(int fromBlock, int toBlock) const {
    return canConnect(fromBlock, 0, toBlock, firstFreeInput(toBlock));
}

const Connection* Circuit::connect(int fromBlock, int fromPort, int toBlock, int toPort) {
    if (!canConnect(fromBlock, fromPort, toBlock, toPort)) return nullptr;
    return join({fromBlock, true, fromPort}, {toBlock, false, toPort});
}

const Connection* Circuit::connect(int fromBlock, int toBlock) {
    return connect(fromBlock, 0, toBlock, firstFreeInput(toBlock));
}

bool Circuit::pinExists(const Pin& pin) const {
    const Block* b = block(pin.block);
    return b && pin.index >= 0 && pin.index < (pin.isOutput ? b->outputCount() : b->inputCount());
}

bool Circuit::isUsed(const Pin& pin) const {
    return std::any_of(connections_.begin(), connections_.end(), [&](const Connection& c) { return c.start() == pin || c.end() == pin; });
}

bool Circuit::canJoin(const Pin& a, const Pin& b) const {
    if (a.block == b.block || !pinExists(a) || !pinExists(b)) return false;
    if (level_ == CellLevel::Circuit) {
        return std::none_of(connections_.begin(), connections_.end(), [&](const Connection& c) {
            return (c.start() == a && c.end() == b) || (c.start() == b && c.end() == a);
        });
    }
    if ((!a.isOutput && isUsed(a)) || (!b.isOutput && isUsed(b))) return false;  // an input accepts a single wire
    auto isAnalyzer = [&](const Pin& pin) { return block(pin.block)->isTwoPortInstrument(); };
    if (a.isOutput == b.isOutput) {  // only an analyzer, with a port that has no other wire
        return isAnalyzer(a) != isAnalyzer(b) && !isUsed(isAnalyzer(a) ? a : b);
    }
    const Pin& output = a.isOutput ? a : b;
    return !isAnalyzer(output) || std::none_of(connections_.begin(), connections_.end(), [&](const Connection& c) {
        return !c.isSignal() && c.end() == output;  // the analyzer port is already on an output
    });
}

const Connection* Circuit::join(const Pin& a, const Pin& b) {
    if (!canJoin(a, b)) return nullptr;
    Pin from = a, to = b;
    if (level_ == CellLevel::System) {  // from the output; between equal sides, away from the block's output or into its input
        const bool startsAtAnalyzer = block(a.block)->isTwoPortInstrument();
        if (a.isOutput != b.isOutput ? b.isOutput : startsAtAnalyzer == a.isOutput) std::swap(from, to);
    }
    connections_.push_back({nextConnectionId_++, from.block, from.index, to.block, to.index, !from.isOutput, to.isOutput});
    return &connections_.back();
}

void Circuit::removeConnection(int connectionId) {
    connections_.erase(std::remove_if(connections_.begin(), connections_.end(),
                                      [&](const Connection& c) { return c.id == connectionId; }),
                       connections_.end());
}

std::vector<int> Circuit::pruneConnections() {
    std::vector<int> removed;
    for (auto it = connections_.begin(); it != connections_.end();) {
        const bool valid = pinExists(it->start()) && pinExists(it->end());
        if (valid) {
            ++it;
        } else {
            removed.push_back(it->id);
            it = connections_.erase(it);
        }
    }
    return removed;
}

Block* Circuit::block(int id) const {
    for (const auto& b : blocks_) {
        if (b->id() == id) return b.get();
    }
    return nullptr;
}

void Circuit::clear() {
    blocks_.clear();
    connections_.clear();
    nextBlockId_ = 1;
    nextConnectionId_ = 1;
    simulatedBandwidthHz_ = 0.0;
}

QJsonObject Circuit::toJson() const {
    std::set<int> all;
    for (const auto& b : blocks_) all.insert(b->id());
    return toJson(all);
}

QJsonObject Circuit::toJson(const std::set<int>& ids) const {
    QJsonArray blockArray;
    for (const auto& b : blocks_) {
        if (!ids.count(b->id())) continue;
        QJsonObject params;
        for (const Parameter& p : b->parameters()) params[p.key] = QJsonValue::fromVariant(p.value);
        QJsonObject o{{"id", b->id()},
                      {"type", b->typeName()},
                      {"name", b->name()},
                      {"x", b->position().x()},
                      {"y", b->position().y()},
                      {"parameters", params}};
        if (b->rotation() != 0) o["rotation"] = b->rotation();
        blockArray.append(o);
    }
    QJsonArray connArray;
    for (const Connection& c : connections_) {
        if (!ids.count(c.fromBlock) || !ids.count(c.toBlock)) continue;
        QJsonObject o{{"from", c.fromBlock}, {"fromPort", c.fromPort}, {"to", c.toBlock}, {"toPort", c.toPort}};
        if (c.fromIsInput) o["fromIsInput"] = true;
        if (c.toIsOutput) o["toIsOutput"] = true;
        connArray.append(o);
    }
    QJsonObject root{{"version", 1}, {"blocks", blockArray}, {"connections", connArray}};
    if (level_ == CellLevel::Circuit) root["level"] = "circuit";
    if (simulatedBandwidthHz_ > 0.0) root["simulatedBandwidthMHz"] = simulatedBandwidthHz_ / 1e6;
    return root;
}

std::unique_ptr<Circuit> Circuit::clone() const {
    auto copy = std::make_unique<Circuit>();
    copy->setCellLibrary(library_);
    copy->fromJson(toJson(), nullptr);
    return copy;
}

void Circuit::readBlock(Block& b, const QJsonObject& o) {
    b.setName(o["name"].toString(b.name()));
    b.setRotation(o["rotation"].toInt(0));
    const QJsonObject params = o["parameters"].toObject();
    for (auto it = params.begin(); it != params.end(); ++it) b.setParameter(it.key(), it.value().toVariant());  // unknown keys are ignored
}

std::vector<int> Circuit::insertCopies(const QJsonObject& root, const QPointF& offset) {
    std::map<int, int> newIds;
    std::vector<int> result;
    for (const QJsonValue& v : root["blocks"].toArray()) {
        const QJsonObject o = v.toObject();
        Block* b = addBlock(o["type"].toString(), QPointF(o["x"].toDouble(), o["y"].toDouble()) + offset);
        if (!b) continue;
        readBlock(*b, o);
        auto taken = [&](const QString& name) {
            return std::any_of(blocks_.begin(), blocks_.end(), [&](const auto& other) { return other.get() != b && other->name() == name; });
        };
        static const QRegularExpression number("\\s+\\d+$");
        const QString name = b->name(), stem = QString(name).remove(number);
        if (b->kind() != Block::Kind::Ground) {
            for (int n = 2; taken(b->name()); ++n) b->setName(QString("%1 %2").arg(stem).arg(n));
        }
        newIds[o["id"].toInt()] = b->id();
        result.push_back(b->id());
    }
    for (const QJsonValue& v : root["connections"].toArray()) {
        const QJsonObject o = v.toObject();
        const auto from = newIds.find(o["from"].toInt()), to = newIds.find(o["to"].toInt());
        if (from == newIds.end() || to == newIds.end()) continue;
        join({from->second, !o["fromIsInput"].toBool(), o["fromPort"].toInt(0)}, {to->second, o["toIsOutput"].toBool(), o["toPort"].toInt(0)});
    }
    return result;
}

bool Circuit::fromJson(const QJsonObject& root, QString* error) {
    clear();
    level_ = root["level"].toString() == "circuit" ? CellLevel::Circuit : CellLevel::System;
    simulatedBandwidthHz_ = root["simulatedBandwidthMHz"].toDouble(0.0) * 1e6;
    for (const QJsonValue& v : root["blocks"].toArray()) {
        const QJsonObject o = v.toObject();
        Block* b = insertBlock(o["type"].toString(), o["id"].toInt(),
                               QPointF(o["x"].toDouble(), o["y"].toDouble()));
        if (!b) {
            if (error) *error = "Unknown block type: " + o["type"].toString();
            clear();
            return false;
        }
        readBlock(*b, o);
    }
    for (const QJsonValue& v : root["connections"].toArray()) {
        const QJsonObject o = v.toObject();
        const Pin from{o["from"].toInt(), !o["fromIsInput"].toBool(), o["fromPort"].toInt(0)};
        const Pin to{o["to"].toInt(), o["toIsOutput"].toBool(), o["toPort"].toInt(0)};
        if (!join(from, to)) {
            if (error) *error = "Invalid connection in file.";
            clear();
            return false;
        }
    }
    return true;
}

}  // namespace rf
