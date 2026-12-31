#pragma once
/// \file GraphItem.h
/// \brief Graph placed on a schematic sheet: a live picture of a spectrum or network display.
/// \ingroup gui

#include <functional>

#include "core/Project.h"
#include "gui/SheetItem.h"

namespace rf {

/// \brief Item that shows a Project::Graph.
///
/// Traces, scale and markers are those of the display, so they are edited in its window.
class GraphItem : public SheetItem {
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
    /// An empty name restores that of the display.
    void setName(const QString& name);
    /// Whether a point of the scene is on the name above the plot.
    bool isOnTitle(const QPointF& scenePos) const;

    void paint(QPainter* painter, const QStyleOptionGraphicsItem* option, QWidget* widget) override;

protected:
    QSizeF sizeFor(const QSizeF& wanted) const override;

private:
    int id_;
    Project::Graph& graph_;
    const Painter& painter_;
};

}  // namespace rf
