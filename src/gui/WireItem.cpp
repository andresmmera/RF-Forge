#include "gui/WireItem.h"

#include <algorithm>
#include <cmath>

#include <QPainter>
#include <QPainterPathStroker>

#include "gui/BlockItem.h"

namespace rf {
namespace {

constexpr qreal kLane = 8.0;   // distance between neighbouring wires
constexpr qreal kStub = 12.0;  // shortest straight piece at a port; keeps clear of the sheet frame, 20 px from the first column

/// Position of the port among those of its side, counted from the middle one.
qreal rank(const PortItem* port) {
    if (!port) return 0.0;
    const Block* block = port->owner()->block();
    return port->index() - ((port->isOutput() ? block->outputCount() : block->inputCount()) - 1) / 2.0;
}

/// Body of the block that owns the port.
QRectF extent(const PortItem* port) { return QRectF(port->owner()->scenePos(), QSizeF(BlockItem::kWidth, port->owner()->height())); }

}  // namespace

WireItem::WireItem(PortItem* from, PortItem* to, int connectionId)
    : from_(from), to_(to), connectionId_(connectionId) {
    setZValue(-1);  // below blocks
    setPen(QPen(Qt::black, 4));  // only used for bounding-rect computation
    if (connectionId >= 0) setFlag(ItemIsSelectable);
    updatePath();
}

void WireItem::setFreeEnd(const QPointF& scenePos) {
    freeEnd_ = scenePos;
    updatePath();
}

void WireItem::updatePath() {
    const QPointF a = from_->scenePos();
    const QPointF b = to_ ? to_->scenePos() : freeEnd_;
    if (from_->owner()->isSymbol()) return updateOrthogonalPath(a, b);
    if (to_ && to_->isOutput() == from_->isOutput()) return updateSameSidePath();
    updateSystemPath(a, b);
}

/// System-level wires also run horizontally and vertically: out of the output to the right, into the input from the left.
/// Wires that turn next to each other because they belong to neighbouring ports keep a distance, in an order without crossings.
void WireItem::updateSystemPath(QPointF a, QPointF b) {
    const PortItem* output = from_;
    const PortItem* input = to_;
    if (!from_->isOutput()) {  // dragged from an input: draw from the loose end (output side)
        std::swap(a, b);
        std::swap(output, input);
    }
    QPainterPath path(a);
    const qreal gap = b.x() - a.x();
    if (gap >= BlockItem::kGrid / 2) {
        const qreal shift = (rank(output) + rank(input)) * kLane * (b.y() < a.y() ? 1 : -1);
        const qreal room = std::max(0.0, gap / 2 - kStub);
        const qreal x = (a.x() + b.x()) / 2 + std::clamp(shift, -room, room);
        path.lineTo(x, a.y());
        path.lineTo(x, b.y());
    } else {  // backward: between the two blocks if one is above the other, otherwise below both
        const QRectF from = output ? extent(output) : QRectF(a, QSizeF(0, 0)), to = input ? extent(input) : QRectF(b, QSizeF(0, 0));
        const qreal upperBottom = std::min(from.bottom(), to.bottom()), lowerTop = std::max(from.top(), to.top());
        const qreal y = lowerTop - upperBottom >= BlockItem::kGrid / 2
                            ? std::max((upperBottom + lowerTop) / 2, lowerTop - BlockItem::kGrid)  // near the lower one: scopes hang below the upper one
                            : std::max(from.bottom(), to.bottom()) + BlockItem::kGrid;
        const qreal right = a.x() + kStub + std::abs(rank(output)) * kLane;
        const qreal left = b.x() - kStub - std::abs(rank(input)) * kLane;
        path.lineTo(right, a.y());
        path.lineTo(right, y);
        path.lineTo(left, y);
        path.lineTo(left, b.y());
    }
    path.lineTo(b);
    prepareGeometryChange();
    setPath(path);
}

/// Wire between two outputs or two inputs (network analyzer): a bracket on that side of both blocks.
void WireItem::updateSameSidePath() {
    const qreal side = from_->isOutput() ? 1.0 : -1.0;
    const PortItem* outer = from_;  // the port that is further out on that side
    const PortItem* inner = to_;
    if ((outer->scenePos().x() - inner->scenePos().x()) * side < 0) std::swap(outer, inner);
    const QPointF a = inner->scenePos(), b = outer->scenePos();
    const QRectF body = extent(outer);
    const qreal x = b.x() + side * (kStub + (std::abs(rank(outer)) + std::abs(rank(inner))) * kLane);
    QPainterPath path(a);
    if (a.x() != b.x() && a.y() > body.top() - kStub && a.y() < body.bottom() + kStub) {  // the outer block is in the way: go below both
        const qreal turn = a.x() + side * (kStub + std::abs(rank(inner)) * kLane);
        const qreal y = std::max(body.bottom(), extent(inner).bottom()) + BlockItem::kGrid;
        path.lineTo(turn, a.y());
        path.lineTo(turn, y);
        path.lineTo(x, y);
    } else {
        path.lineTo(x, a.y());
    }
    path.lineTo(x, b.y());
    path.lineTo(b);
    if (inner != from_) path = path.toReversed();
    prepareGeometryChange();
    setPath(path);
}

/// Circuit-level wires run horizontally and vertically, leaving each pin along its axis.
void WireItem::updateOrthogonalPath(const QPointF& a, const QPointF& b) {
    const bool horizontalA = std::abs(from_->outward().x()) > 0.5;
    const bool horizontalB = to_ ? std::abs(to_->outward().x()) > 0.5 : !horizontalA;
    QPainterPath path(a);
    if (horizontalA && horizontalB) {
        const qreal x = std::round((a.x() + b.x()) / 2.0 / BlockItem::kGrid) * BlockItem::kGrid;
        path.lineTo(x, a.y());
        path.lineTo(x, b.y());
    } else if (!horizontalA && !horizontalB) {
        const qreal y = std::round((a.y() + b.y()) / 2.0 / BlockItem::kGrid) * BlockItem::kGrid;
        path.lineTo(a.x(), y);
        path.lineTo(b.x(), y);
    } else {
        path.lineTo(horizontalA ? QPointF(b.x(), a.y()) : QPointF(a.x(), b.y()));
    }
    path.lineTo(b);
    prepareGeometryChange();
    setPath(path);
}

QPainterPath WireItem::shape() const {
    QPainterPathStroker stroker;
    stroker.setWidth(12.0);  // generous hit area for easy selection
    return stroker.createStroke(path());
}

void WireItem::paint(QPainter* painter, const QStyleOptionGraphicsItem*, QWidget*) {
    painter->setRenderHint(QPainter::Antialiasing);
    const bool selected = isSelected();
    const QColor normal(from_->owner()->isSymbol() ? "#2c3e50" : "#7f8c8d");
    painter->setPen(QPen(selected ? QColor("#e67e22") : normal, selected ? 3.0 : 2.0,
                         connectionId_ < 0 ? Qt::DashLine : Qt::SolidLine));
    painter->setBrush(Qt::NoBrush);
    painter->drawPath(path());
}

}  // namespace rf
