#include "gui/GraphItem.h"

#include <algorithm>
#include <cmath>

#include <QCursor>
#include <QGraphicsSceneHoverEvent>
#include <QGraphicsSceneMouseEvent>
#include <QPainter>

#include "gui/BlockItem.h"
#include "gui/Style.h"

namespace rf {
namespace {

constexpr qreal kTitleHeight = 20.0;
constexpr qreal kHandle = 14.0;
constexpr qreal kMinWidth = 260.0, kMinHeight = 200.0;

qreal snap(qreal v) { return std::round(v / BlockItem::kGrid) * BlockItem::kGrid; }

}  // namespace

GraphItem::GraphItem(int id, Project::Graph& graph, const Painter& painter) : id_(id), graph_(graph), painter_(painter) {
    setFlags(ItemIsMovable | ItemIsSelectable | ItemSendsGeometryChanges);
    setAcceptHoverEvents(true);
    setZValue(-2);  // behind wires and blocks
    setPos(graph.rect.topLeft());
}

void GraphItem::setDisplay(const QString& display) {
    graph_.display = display;
    update();
}

bool GraphItem::onHandle(const QPointF& p) const {
    const QRectF f = frame();
    return isSelected() && QRectF(f.right() - kHandle, f.bottom() - kHandle, kHandle, kHandle).contains(p);
}

QRectF GraphItem::boundingRect() const { return frame().adjusted(-2, -2, 2, 2); }

void GraphItem::paint(QPainter* p, const QStyleOptionGraphicsItem*, QWidget*) {
    const QRectF f = frame();
    p->setRenderHint(QPainter::Antialiasing);
    p->fillRect(f, Qt::white);
    p->setPen(Qt::black);
    p->setFont(pixelFont(12, true));
    p->drawText(QRectF(0, 0, f.width(), kTitleHeight), Qt::AlignCenter, graph_.display);
    if (painter_) {
        p->save();
        p->translate(0, kTitleHeight);
        painter_(graph_.display, *p, QSizeF(f.width(), f.height() - kTitleHeight).toSize());
        p->restore();
    }
    p->setPen(QPen(isSelected() ? QColor("#e67e22") : QColor("#34495e"), isSelected() ? 2.0 : 1.0));
    p->setBrush(Qt::NoBrush);
    p->drawRect(f);
    if (isSelected()) {
        for (qreal d : {4.0, 8.0, 12.0}) p->drawLine(QPointF(f.right() - d, f.bottom() - 1), QPointF(f.right() - 1, f.bottom() - d));
    }
}

QVariant GraphItem::itemChange(GraphicsItemChange change, const QVariant& value) {
    if (change == ItemPositionChange) return QPointF(snap(value.toPointF().x()), snap(value.toPointF().y()));
    if (change == ItemPositionHasChanged) graph_.rect.moveTopLeft(pos());
    return QGraphicsItem::itemChange(change, value);
}

void GraphItem::mousePressEvent(QGraphicsSceneMouseEvent* event) {
    resizing_ = event->button() == Qt::LeftButton && onHandle(event->pos());
    if (!resizing_) QGraphicsItem::mousePressEvent(event);
}

void GraphItem::mouseMoveEvent(QGraphicsSceneMouseEvent* event) {
    if (!resizing_) return QGraphicsItem::mouseMoveEvent(event);
    prepareGeometryChange();
    graph_.rect.setSize({std::max(kMinWidth, snap(event->pos().x())), std::max(kMinHeight, snap(event->pos().y()))});
}

void GraphItem::mouseReleaseEvent(QGraphicsSceneMouseEvent* event) {
    if (!resizing_) QGraphicsItem::mouseReleaseEvent(event);
    resizing_ = false;
}

void GraphItem::hoverMoveEvent(QGraphicsSceneHoverEvent* event) {
    if (onHandle(event->pos())) setCursor(Qt::SizeFDiagCursor);
    else unsetCursor();
}

}  // namespace rf
