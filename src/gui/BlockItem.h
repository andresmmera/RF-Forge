#pragma once
/// \file BlockItem.h
/// \brief Graphics items for a schematic block and its connection ports.
/// \ingroup gui

#include <QGraphicsEllipseItem>
#include <QGraphicsItem>
#include <QList>
#include <QVector>

#include "core/Block.h"

namespace rf {

class BlockItem;
class WireItem;

/// \brief Small circle at the block edge; wires start/end here.
class PortItem : public QGraphicsEllipseItem {
public:
    enum { Type = UserType + 1 };
    static constexpr qreal kRadius = 6.0;

    PortItem(BlockItem* owner, bool isOutput, int index);

    int type() const override { return Type; }
    BlockItem* owner() const { return owner_; }
    bool isOutput() const { return isOutput_; }
    int index() const { return index_; }  ///< Port number on the block (0-based).

private:
    BlockItem* owner_;
    bool isOutput_;
    int index_;
};

/// \brief Visual representation of one rf::Block. The item does not own the
/// block; the Circuit does. Ports are created from the block's port counts and
/// follow later changes (see syncPorts()).
class BlockItem : public QGraphicsItem {
public:
    enum { Type = UserType + 2 };
    static constexpr qreal kWidth = 150.0;
    static constexpr qreal kHeight = 66.0;   ///< Minimum height; grows with the port count.
    static constexpr qreal kGrid = 20.0;     ///< Blocks snap to this grid.

    explicit BlockItem(Block* block);

    int type() const override { return Type; }
    Block* block() const { return block_; }
    qreal height() const { return height_; }
    PortItem* inputPort(int index) const { return inputs_.value(index, nullptr); }
    PortItem* outputPort(int index) const { return outputs_.value(index, nullptr); }

    /// \brief Re-creates / removes ports after the block's port counts changed and
    /// re-positions the existing ones. Wires on vanished ports must be removed first.
    void syncPorts();

    void addWire(WireItem* wire) { wires_.append(wire); }
    void removeWire(WireItem* wire) { wires_.removeAll(wire); }

    QRectF boundingRect() const override;
    void paint(QPainter* painter, const QStyleOptionGraphicsItem* option, QWidget* widget) override;

protected:
    QVariant itemChange(GraphicsItemChange change, const QVariant& value) override;

private:
    Block* block_;
    qreal height_ = kHeight;
    QVector<PortItem*> inputs_;
    QVector<PortItem*> outputs_;
    QList<WireItem*> wires_;
};

}  // namespace rf
