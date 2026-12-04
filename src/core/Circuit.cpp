#include "core/Circuit.h"

#include <algorithm>

#include <QJsonArray>

#include "core/BlockFactory.h"

namespace rf {

Block* Circuit::insertBlock(const QString& typeName, int id, const QPointF& position) {
    std::unique_ptr<Block> block = BlockFactory::create(typeName, id);
    if (!block) return nullptr;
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
    const Block* from = block(fromBlock);
    const Block* to = block(toBlock);
    if (!from || !to || fromBlock == toBlock) return false;
    if (fromPort < 0 || fromPort >= from->outputCount() || toPort < 0 || toPort >= to->inputCount()) return false;
    // An input port accepts a single wire.
    return std::none_of(connections_.begin(), connections_.end(), [&](const Connection& c) {
        return c.toBlock == toBlock && c.toPort == toPort;
    });
}

int Circuit::firstFreeInput(int blockId) const {
    const Block* b = block(blockId);
    if (!b) return -1;
    for (int port = 0; port < b->inputCount(); ++port) {
        const bool used = std::any_of(connections_.begin(), connections_.end(), [&](const Connection& c) {
            return c.toBlock == blockId && c.toPort == port;
        });
        if (!used) return port;
    }
    return -1;
}

bool Circuit::canConnect(int fromBlock, int toBlock) const {
    return canConnect(fromBlock, 0, toBlock, firstFreeInput(toBlock));
}

const Connection* Circuit::connect(int fromBlock, int fromPort, int toBlock, int toPort) {
    if (!canConnect(fromBlock, fromPort, toBlock, toPort)) return nullptr;
    connections_.push_back({nextConnectionId_++, fromBlock, fromPort, toBlock, toPort});
    return &connections_.back();
}

const Connection* Circuit::connect(int fromBlock, int toBlock) {
    return connect(fromBlock, 0, toBlock, firstFreeInput(toBlock));
}

void Circuit::removeConnection(int connectionId) {
    connections_.erase(std::remove_if(connections_.begin(), connections_.end(),
                                      [&](const Connection& c) { return c.id == connectionId; }),
                       connections_.end());
}

std::vector<int> Circuit::pruneConnections() {
    std::vector<int> removed;
    for (auto it = connections_.begin(); it != connections_.end();) {
        const Block* from = block(it->fromBlock);
        const Block* to = block(it->toBlock);
        const bool valid = from && to && it->fromPort < from->outputCount() && it->toPort < to->inputCount();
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
}

QJsonObject Circuit::toJson() const {
    QJsonArray blockArray;
    for (const auto& b : blocks_) {
        QJsonObject params;
        for (const Parameter& p : b->parameters()) params[p.key] = QJsonValue::fromVariant(p.value);
        blockArray.append(QJsonObject{{"id", b->id()},
                                      {"type", b->typeName()},
                                      {"name", b->name()},
                                      {"x", b->position().x()},
                                      {"y", b->position().y()},
                                      {"parameters", params}});
    }
    QJsonArray connArray;
    for (const Connection& c : connections_) {
        connArray.append(QJsonObject{{"from", c.fromBlock}, {"fromPort", c.fromPort},
                                     {"to", c.toBlock}, {"toPort", c.toPort}});
    }
    return QJsonObject{{"version", 1}, {"blocks", blockArray}, {"connections", connArray}};
}

bool Circuit::fromJson(const QJsonObject& root, QString* error) {
    clear();
    for (const QJsonValue& v : root["blocks"].toArray()) {
        const QJsonObject o = v.toObject();
        Block* b = insertBlock(o["type"].toString(), o["id"].toInt(),
                               QPointF(o["x"].toDouble(), o["y"].toDouble()));
        if (!b) {
            if (error) *error = "Unknown block type: " + o["type"].toString();
            clear();
            return false;
        }
        b->setName(o["name"].toString(b->name()));
        const QJsonObject params = o["parameters"].toObject();
        for (auto it = params.begin(); it != params.end(); ++it) {
            b->setParameter(it.key(), it.value().toVariant());  // unknown keys are ignored
        }
    }
    for (const QJsonValue& v : root["connections"].toArray()) {
        const QJsonObject o = v.toObject();
        if (!connect(o["from"].toInt(), o["fromPort"].toInt(0), o["to"].toInt(), o["toPort"].toInt(0))) {
            if (error) *error = "Invalid connection in file.";
            clear();
            return false;
        }
    }
    return true;
}

}  // namespace rf
