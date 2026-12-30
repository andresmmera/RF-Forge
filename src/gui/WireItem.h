#pragma once
/// \file WireItem.h
/// A wire between an output port and an input port (or a free end while the
/// user is still dragging it).

#include <QGraphicsPathItem>

namespace rf {

class PortItem;

/// \brief Graphics item for a wire between two ports.
class WireItem : public QGraphicsPathItem {
public:
    enum { Type = UserType + 3 };

    /// \param from          Port where the wire starts (an output, or an input when it is dragged from one).
    /// \param to            Input port where it ends, or nullptr while the wire is being dragged.
    /// \param connectionId  Circuit connection this wire shows, or -1 while dragging.
    WireItem(PortItem* from, PortItem* to, int connectionId);

    int type() const override { return Type; }
    int connectionId() const { return connectionId_; }
    PortItem* from() const { return from_; }
    PortItem* to() const { return to_; }

    /// Position of the loose end while dragging (ignored once `to` is set).
    void setFreeEnd(const QPointF& scenePos);
    /// Recomputes the path; call after either end moves.
    void updatePath();

    QPainterPath shape() const override;
    void paint(QPainter* painter, const QStyleOptionGraphicsItem* option, QWidget* widget) override;

private:
    void updateSystemPath(QPointF a, QPointF b);
    void updateSameSidePath();
    void updateOrthogonalPath(const QPointF& a, const QPointF& b);

    PortItem* from_;
    PortItem* to_;
    int connectionId_;
    QPointF freeEnd_;
};

}  // namespace rf
