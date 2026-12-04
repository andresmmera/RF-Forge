#include "gui/BlockItem.h"

#include <algorithm>
#include <cmath>

#include <QFontMetrics>
#include <QPainter>

#include "gui/BlockSymbols.h"
#include "gui/Style.h"
#include "gui/WireItem.h"

namespace rf {

PortItem::PortItem(BlockItem* owner, bool isOutput, int index)
    : QGraphicsEllipseItem(-kRadius, -kRadius, 2 * kRadius, 2 * kRadius, owner),
      owner_(owner),
      isOutput_(isOutput),
      index_(index) {
    setBrush(isOutput ? QColor("#27ae60") : QColor("#2980b9"));
    setPen(QPen(Qt::black, 1.0));
    setZValue(2);
}

BlockItem::BlockItem(Block* block) : block_(block) {
    setFlags(ItemIsMovable | ItemIsSelectable | ItemSendsGeometryChanges);
    setPos(block->position());
    syncPorts();
}

void BlockItem::syncPorts() {
    const int nIn = block_->inputCount(), nOut = block_->outputCount();
    const qreal newHeight = std::max(kHeight, 22.0 * std::max(nIn, nOut) + 22.0);
    if (newHeight != height_) {
        prepareGeometryChange();
        height_ = newHeight;
    }
    auto sync = [&](QVector<PortItem*>& ports, int count, bool isOutput) {
        while (ports.size() > count) delete ports.takeLast();
        while (ports.size() < count) ports.append(new PortItem(this, isOutput, static_cast<int>(ports.size())));
        for (int i = 0; i < count; ++i) {
            ports[i]->setPos(isOutput ? kWidth : 0.0, height_ * (i + 1) / (count + 1));
            ports[i]->setToolTip(isOutput ? block_->outputName(i) : block_->inputName(i));
        }
    };
    sync(inputs_, nIn, false);
    sync(outputs_, nOut, true);
    for (WireItem* wire : wires_) wire->updatePath();
    update();
}

QRectF BlockItem::boundingRect() const {
    const qreal m = PortItem::kRadius + 12;  // room for the port numbers
    return QRectF(-m, -2, kWidth + 2 * m, height_ + 4);
}

void BlockItem::paint(QPainter* p, const QStyleOptionGraphicsItem*, QWidget*) {
    p->setRenderHint(QPainter::Antialiasing);
    const QRectF body(0, 0, kWidth, height_);
    p->setPen(QPen(isSelected() ? QColor("#e67e22") : QColor("#34495e"), isSelected() ? 2.5 : 1.5));
    p->setBrush(BlockSymbols::fillColor(block_->kind()));
    p->drawRoundedRect(body, 6, 6);

    p->setPen(QPen(QColor("#2c3e50"), 1.5));
    BlockSymbols::drawSymbol(p, block_->kind(), QRectF(10, 8, 28, 18));

    p->setPen(Qt::black);
    const QFont title = pixelFont(12, true);
    p->setFont(title);
    const QString name = QFontMetrics(title).elidedText(block_->name(), Qt::ElideRight, int(kWidth - 52));
    p->drawText(QRectF(44, 6, kWidth - 50, 22), Qt::AlignVCenter | Qt::AlignLeft, name);

    p->setFont(pixelFont(10));
    p->drawText(QRectF(8, 30, kWidth - 16, height_ - 32), Qt::AlignTop | Qt::AlignLeft, block_->summary());

    // Port numbers outside the body when there are several ports on a side.
    p->setFont(pixelFont(9));
    p->setPen(QColor("#555"));
    for (PortItem* port : inputs_) {
        if (inputs_.size() > 1) p->drawText(QRectF(-18, port->pos().y() - 7, 9, 14), Qt::AlignCenter, QString::number(port->index() + 1));
    }
    for (PortItem* port : outputs_) {
        if (outputs_.size() > 1) p->drawText(QRectF(kWidth + 9, port->pos().y() - 7, 9, 14), Qt::AlignCenter, QString::number(port->index() + 1));
    }
}

QVariant BlockItem::itemChange(GraphicsItemChange change, const QVariant& value) {
    if (change == ItemPositionChange) {  // snap to grid
        const QPointF p = value.toPointF();
        return QPointF(std::round(p.x() / kGrid) * kGrid, std::round(p.y() / kGrid) * kGrid);
    }
    if (change == ItemPositionHasChanged) {  // keep model and wires in sync
        block_->setPosition(pos());
        for (WireItem* wire : wires_) wire->updatePath();
    }
    return QGraphicsItem::itemChange(change, value);
}

}  // namespace rf
