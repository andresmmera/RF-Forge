#include "gui/GraphItem.h"

#include <algorithm>

#include <QPainter>

#include "gui/Style.h"

namespace rf {
namespace {
constexpr qreal kTitleHeight = 20.0;
constexpr qreal kMinWidth = 260.0, kMinHeight = 200.0;
}  // namespace

GraphItem::GraphItem(int id, Project::Graph& graph, const Painter& painter)
    : SheetItem(graph.rect), id_(id), graph_(graph), painter_(painter) {
    setZValue(-2);  // behind wires and blocks
}

void GraphItem::setDisplay(const QString& display) {
    graph_.display = display;
    update();
}

QSizeF GraphItem::sizeFor(const QSizeF& wanted) const {
    return {std::max(kMinWidth, snap(wanted.width())), std::max(kMinHeight, snap(wanted.height()))};
}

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
    p->setPen(QPen(QColor("#34495e"), 1.0));
    p->setBrush(Qt::NoBrush);
    p->drawRect(f);
    paintSelection(p);
}

}  // namespace rf
