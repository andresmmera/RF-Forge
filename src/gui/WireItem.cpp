#include "gui/WireItem.h"

#include <algorithm>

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
    if (!from_->isOutput()) std::swap(a, b);  // dragged from an input: draw from the loose end (output side)
    const qreal dx = std::clamp<qreal>(std::abs(b.x() - a.x()) / 2.0, 40.0, 120.0);  // bounded so backward wires stay tidy
    QPainterPath path(a);
    path.cubicTo(a + QPointF(dx, 0), b - QPointF(dx, 0), b);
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
    painter->setPen(QPen(selected ? QColor("#e67e22") : QColor("#7f8c8d"), selected ? 3.0 : 2.0,
                         connectionId_ < 0 ? Qt::DashLine : Qt::SolidLine));
    painter->setBrush(Qt::NoBrush);
    painter->drawPath(path());
}

}  // namespace rf
