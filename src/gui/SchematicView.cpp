#include "gui/SchematicView.h"

#include <algorithm>
#include <cmath>

#include <QPainter>
#include <QWheelEvent>

namespace rf {

SchematicView::SchematicView(QWidget* parent) : QGraphicsView(parent) {
    setRenderHint(QPainter::Antialiasing);
    setDragMode(QGraphicsView::RubberBandDrag);
    setTransformationAnchor(QGraphicsView::AnchorUnderMouse);
}

void SchematicView::zoomBy(double factor) {
    const double current = transform().m11();
    const double target = std::clamp(current * factor, 0.05, 4.0);
    scale(target / current, target / current);
}

void SchematicView::fitArea(const QRectF& area) {
    fitInView(area, Qt::KeepAspectRatio);
    if (transform().m11() > 1.0) {  // never magnify small drawings
        resetTransform();
        centerOn(area.center());
    }
}

void SchematicView::wheelEvent(QWheelEvent* event) {
    if (event->modifiers() & Qt::ControlModifier) {
        zoomBy(std::pow(1.0015, event->angleDelta().y()));
        event->accept();
        return;
    }
    QGraphicsView::wheelEvent(event);
}

}  // namespace rf
