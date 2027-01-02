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
    const bool anySide = owner->block()->isTwoPortInstrument();  // it can be wired to inputs and to outputs
    setBrush(anySide ? QColor("#8e44ad") : isOutput ? QColor("#27ae60") : QColor("#2980b9"));
    setPen(QPen(Qt::black, 1.0));
    setZValue(2);
}

void PortItem::paint(QPainter* painter, const QStyleOptionGraphicsItem* option, QWidget* widget) {
    QGraphicsEllipseItem::paint(painter, option, widget);
    if (!owner_->block()->isTwoPortInstrument()) return;
    painter->setFont(pixelFont(10, true));
    painter->setPen(Qt::white);
    painter->drawText(rect(), Qt::AlignCenter, isOutput_ ? "1" : "2");
}

Pin PortItem::pin() const { return {owner_->block()->id(), isOutput_, index_}; }

QPointF PortItem::outward() const {
    QPointF local(isOutput_ ? 1 : -1, 0);
    if (owner_->block()->kind() == Block::Kind::Ground) local = QPointF(0, -1);
    return QTransform().rotate(owner_->rotation()).map(local);
}

BlockItem::BlockItem(Block* block)
    : block_(block), symbol_(block->level() == CellLevel::Circuit && block->inputCount() + block->outputCount() > 0) {
    setFlags(ItemIsMovable | ItemIsSelectable | ItemSendsGeometryChanges);
    setPos(block->position());
    if (symbol_) setRotation(block->rotation());
    syncPorts();
}

void BlockItem::rotateBlock() {
    if (!symbol_) return;
    prepareGeometryChange();
    block_->setRotation(block_->rotation() + 90);
    setRotation(block_->rotation());
    for (WireItem* wire : wires_) wire->updatePath();
}

void BlockItem::addWire(WireItem* wire) {
    wires_.append(wire);
    updatePinMarks();
}

void BlockItem::removeWire(WireItem* wire) {
    wires_.removeAll(wire);
    updatePinMarks();
}

void BlockItem::updatePinMarks() {
    if (!symbol_) return;
    for (const auto* ports : {&inputs_, &outputs_}) {
        for (PortItem* port : *ports) {
            const auto count = std::count_if(wires_.begin(), wires_.end(), [&](const WireItem* w) { return w->from() == port || w->to() == port; });
            const qreal r = count > 1 ? 4.0 : 3.0;
            port->setRect(-r, -r, 2 * r, 2 * r);
            port->setBrush(count > 0 ? QColor("#2c3e50") : QColor(Qt::white));
            port->setPen(QPen(count > 0 ? QColor("#2c3e50") : QColor("#c0392b"), 1.4));
        }
    }
}

void BlockItem::syncPorts() {
    const int nIn = block_->inputCount(), nOut = block_->outputCount();
    const qreal newHeight = symbol_ ? 2.0 * BlockSymbols::elementHalfHeight(*block_) : std::max({kHeight, 22.0 * std::max(nIn, nOut) + 22.0, 36.0 + 13.0 * (block_->summary().count('\n') + 1)});
    if (newHeight != height_) {
        prepareGeometryChange();
        height_ = newHeight;
    }
    auto sync = [&](QVector<PortItem*>& ports, int count, bool isOutput) {
        while (ports.size() > count) delete ports.takeLast();
        while (ports.size() < count) ports.append(new PortItem(this, isOutput, static_cast<int>(ports.size())));
        for (int i = 0; i < count; ++i) {
            ports[i]->setPos(symbol_ ? BlockSymbols::elementPin(*block_, isOutput, i)
                                     : QPointF(isOutput ? kWidth : 0.0, height_ * (i + 1) / (count + 1)));
            ports[i]->setToolTip(isOutput ? block_->outputName(i) : block_->inputName(i));
        }
    };
    sync(inputs_, nIn, false);
    sync(outputs_, nOut, true);
    if (symbol_) prepareGeometryChange();  // the label may have changed
    updatePinMarks();
    for (WireItem* wire : wires_) wire->updatePath();
    update();
}

QRectF BlockItem::symbolBody() const {
    if (block_->kind() == Block::Kind::Ground) return QRectF(-12, 0, 24, 22);
    return QRectF(-30, -height_ / 2, 60, height_);
}

QString BlockItem::label() const {
    if (block_->kind() == Block::Kind::Ground) return QString();
    const QString value = block_->summary();
    return value.isEmpty() ? block_->name() : block_->name() + "\n" + value;
}

QRectF BlockItem::labelRect() const {
    const QString text = label();
    if (text.isEmpty()) return {};
    const QFontMetrics fm(pixelFont(11));
    const QSizeF size = fm.size(0, text) + QSize(4, 2);
    const qreal h = height_ / 2 + 3;
    if (block_->rotation() % 180 == 0) return QRectF(QPointF(-size.width() / 2, h), size);  // below
    return QRectF(QPointF(h, -size.height() / 2), size);                                     // to the right
}

QPainterPath BlockItem::shape() const {
    QPainterPath path;
    if (symbol_) path.addRect(symbolBody());
    else path.addRect(QRectF(0, 0, kWidth, height_));
    return path;
}

void BlockItem::paintSymbol(QPainter* p) {
    const QColor ink(isSelected() ? "#e67e22" : "#2c3e50");
    p->setPen(QPen(ink, isSelected() ? 2.4 : 1.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    BlockSymbols::drawElement(p, *block_);

    p->rotate(-rotation());  // text is always upright
    p->setPen(Qt::black);
    p->setFont(pixelFont(11));
    p->drawText(labelRect(), block_->rotation() % 180 == 0 ? Qt::AlignCenter : Qt::AlignLeft | Qt::AlignVCenter, label());
    if (block_->kind() == Block::Kind::Port) {
        p->setFont(pixelFont(13, true));
        const QPointF centre = QTransform().rotate(rotation()).map(QPointF(4, 0));
        p->drawText(QRectF(centre - QPointF(12, 10), QSizeF(24, 20)), Qt::AlignCenter, QString::number(block_->number("port"), 'f', 0));
    }
    p->rotate(rotation());

    if (inputs_.size() + outputs_.size() > 2) {  // pin numbers
        p->setFont(pixelFont(9));
        p->setPen(QColor("#777"));
        for (const auto* ports : {&inputs_, &outputs_}) {
            for (PortItem* port : *ports) {
                const QString number = port->isOutput() ? block_->outputName(port->index()) : block_->inputName(port->index());
                p->drawText(QRectF(port->pos() + QPointF(port->isOutput() ? -12 : 0, -13), QSizeF(12, 12)), Qt::AlignCenter, number);
            }
        }
    }
}

QRectF BlockItem::boundingRect() const {
    if (symbol_) {
        const QRectF body(-46, -height_ / 2 - 14, 92, height_ + 28);
        return body.united(QTransform().rotate(-block_->rotation()).mapRect(labelRect())).adjusted(-2, -2, 2, 2);
    }
    const qreal m = PortItem::kRadius + 12;  // room for the port numbers
    return QRectF(-m, -2, kWidth + 2 * m, height_ + 4);
}

void BlockItem::paint(QPainter* p, const QStyleOptionGraphicsItem*, QWidget*) {
    p->setRenderHint(QPainter::Antialiasing);
    if (symbol_) return paintSymbol(p);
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

    // Port numbers outside the body when there are several ports on a side; one-letter names (I, Q) instead of them.
    auto mark = [](const QString& name, int index) { return name.size() == 1 ? name : QString::number(index + 1); };
    p->setFont(pixelFont(9));
    p->setPen(QColor("#555"));
    for (PortItem* port : inputs_) {
        if (inputs_.size() > 1) p->drawText(QRectF(-18, port->pos().y() - 7, 9, 14), Qt::AlignCenter, mark(block_->inputName(port->index()), port->index()));
    }
    for (PortItem* port : outputs_) {
        if (outputs_.size() > 1) p->drawText(QRectF(kWidth + 9, port->pos().y() - 7, 9, 14), Qt::AlignCenter, mark(block_->outputName(port->index()), port->index()));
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
