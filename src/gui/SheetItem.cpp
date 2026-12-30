#include "gui/SheetItem.h"

#include <cmath>

#include <QCursor>
#include <QGraphicsSceneHoverEvent>
#include <QGraphicsSceneMouseEvent>
#include <QPainter>

#include "gui/BlockItem.h"

namespace rf {
namespace {
constexpr qreal kHandle = 14.0;
}

SheetItem::SheetItem(QRectF& rect) : rect_(rect) {
    setFlags(ItemIsMovable | ItemIsSelectable | ItemSendsGeometryChanges);
    setAcceptHoverEvents(true);
    setPos(rect.topLeft());
}

qreal SheetItem::snap(qreal v) { return std::round(v / BlockItem::kGrid) * BlockItem::kGrid; }

void SheetItem::setSize(const QSizeF& size) {
    prepareGeometryChange();
    rect_.setSize(size);
}

bool SheetItem::onHandle(const QPointF& p) const {
    const QRectF f = frame();
    return isSelected() && QRectF(f.right() - kHandle, f.bottom() - kHandle, kHandle, kHandle).contains(p);
}

QRectF SheetItem::boundingRect() const { return frame().adjusted(-2, -2, 2, 2); }

void SheetItem::paintSelection(QPainter* p) const {
    if (!isSelected()) return;
    const QRectF f = frame();
    p->setPen(QPen(QColor("#e67e22"), 2.0));
    p->setBrush(Qt::NoBrush);
    p->drawRect(f);
    for (qreal d : {4.0, 8.0, 12.0}) p->drawLine(QPointF(f.right() - d, f.bottom() - 1), QPointF(f.right() - 1, f.bottom() - d));
}

QVariant SheetItem::itemChange(GraphicsItemChange change, const QVariant& value) {
    if (change == ItemPositionChange) return QPointF(snap(value.toPointF().x()), snap(value.toPointF().y()));
    if (change == ItemPositionHasChanged) rect_.moveTopLeft(pos());
    return QGraphicsItem::itemChange(change, value);
}

void SheetItem::mousePressEvent(QGraphicsSceneMouseEvent* event) {
    resizing_ = event->button() == Qt::LeftButton && onHandle(event->pos());
    if (!resizing_) QGraphicsItem::mousePressEvent(event);
}

void SheetItem::mouseMoveEvent(QGraphicsSceneMouseEvent* event) {
    if (resizing_) setSize(sizeFor({event->pos().x(), event->pos().y()}));
    else QGraphicsItem::mouseMoveEvent(event);
}

void SheetItem::mouseReleaseEvent(QGraphicsSceneMouseEvent* event) {
    if (!resizing_) QGraphicsItem::mouseReleaseEvent(event);
    resizing_ = false;
}

void SheetItem::hoverMoveEvent(QGraphicsSceneHoverEvent* event) {
    if (onHandle(event->pos())) setCursor(Qt::SizeFDiagCursor);
    else unsetCursor();
}

}  // namespace rf
