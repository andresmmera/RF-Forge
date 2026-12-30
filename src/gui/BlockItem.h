#pragma once
/// \file BlockItem.h
/// \brief Graphics items for a schematic block and its connection ports.
/// \ingroup gui

#include <QGraphicsEllipseItem>
#include <QGraphicsItem>
#include <QList>
#include <QVector>

#include "core/Circuit.h"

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
    Pin pin() const;
    /// Direction in which a wire leaves the port, in scene coordinates.
    QPointF outward() const;
    /// Adds the port number to the ports of a network or noise figure analyzer.
    void paint(QPainter* painter, const QStyleOptionGraphicsItem* option, QWidget* widget) override;

private:
    BlockItem* owner_;
    bool isOutput_;
    int index_;
};

/// \brief Visual representation of one rf::Block. The item does not own the
/// block; the Circuit does. Ports are created from the block's port counts and
/// follow later changes (see syncPorts()).
///
/// System-level blocks are boxes with the origin at the top-left corner. Circuit-level elements
/// with pins are drawn as component symbols with the origin at the centre, and can be rotated.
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
    bool isSymbol() const { return symbol_; }
    PortItem* port(const Pin& pin) const { return (pin.isOutput ? outputs_ : inputs_).value(pin.index, nullptr); }
    /// Turns a symbol by a quarter turn clockwise (no effect on boxes).
    void rotateBlock();

    /// \brief Re-creates / removes ports after the block's port counts changed and
    /// re-positions the existing ones. Wires on vanished ports must be removed first.
    void syncPorts();

    void addWire(WireItem* wire);
    void removeWire(WireItem* wire);

    QRectF boundingRect() const override;
    QPainterPath shape() const override;
    void paint(QPainter* painter, const QStyleOptionGraphicsItem* option, QWidget* widget) override;

protected:
    QVariant itemChange(GraphicsItemChange change, const QVariant& value) override;

private:
    void paintSymbol(QPainter* painter);
    QRectF symbolBody() const;  ///< Symbol without its pins and label.
    QRectF labelRect() const;   ///< Name and value, in upright coordinates around the centre.
    QString label() const;
    void updatePinMarks();      ///< Unconnected pins are hollow, junctions are large dots.

    Block* block_;
    bool symbol_;
    qreal height_ = kHeight;
    QVector<PortItem*> inputs_;
    QVector<PortItem*> outputs_;
    QList<WireItem*> wires_;
};

}  // namespace rf
