#include "gui/WireItem.h"

#include <algorithm>
#include <cmath>

#include <QPainter>
#include <QPainterPathStroker>

#include "gui/BlockItem.h"

namespace rf {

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
    QPointF a = from_->scenePos();
    QPointF b = to_ ? to_->scenePos() : freeEnd_;
    if (from_->owner()->isSymbol()) return updateOrthogonalPath(a, b);
    if (!from_->isOutput()) std::swap(a, b);  // dragged from an input: draw from the loose end (output side)
    const qreal dx = std::clamp<qreal>(std::abs(b.x() - a.x()) / 2.0, 40.0, 120.0);  // bounded so backward wires stay tidy
    QPainterPath path(a);
    path.cubicTo(a + QPointF(dx, 0), b - QPointF(dx, 0), b);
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
