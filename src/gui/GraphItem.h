#pragma once
/// \file GraphItem.h
/// \brief Graph placed on a schematic sheet: a live picture of a spectrum or network display.
/// \ingroup gui

#include <functional>

#include <QGraphicsItem>

#include "core/Project.h"

namespace rf {

/// \brief Item that shows a Project::Graph. It can be moved, and resized by its bottom right corner.
///
/// Traces, scale and markers are those of the display, so they are edited in its window.
class GraphItem : public QGraphicsItem {
public:
    enum { Type = UserType + 4 };
    /// Draws the plot of a display in (0, 0, size).
    using Painter = std::function<void(const QString& display, QPainter& painter, const QSize& size)>;

    /// \param graph   The model; must outlive the item.
    /// \param painter Shared by all graphs of the scene; may be empty.
    GraphItem(int id, Project::Graph& graph, const Painter& painter);

    int type() const override { return Type; }
    int id() const { return id_; }
    const QString& display() const { return graph_.display; }
    void setDisplay(const QString& display);

    QRectF boundingRect() const override;
    void paint(QPainter* painter, const QStyleOptionGraphicsItem* option, QWidget* widget) override;

protected:
    QVariant itemChange(GraphicsItemChange change, const QVariant& value) override;
    void mousePressEvent(QGraphicsSceneMouseEvent* event) override;
    void mouseMoveEvent(QGraphicsSceneMouseEvent* event) override;
    void mouseReleaseEvent(QGraphicsSceneMouseEvent* event) override;
    void hoverMoveEvent(QGraphicsSceneHoverEvent* event) override;

private:
    QRectF frame() const { return {QPointF(0, 0), graph_.rect.size()}; }
    bool onHandle(const QPointF& position) const;

    int id_;
    Project::Graph& graph_;
    const Painter& painter_;
    bool resizing_ = false;
};

}  // namespace rf
