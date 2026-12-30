#pragma once
/// \file SheetItem.h
/// \brief Base of the items that are placed on a sheet next to the schematic: graphs, text blocks and images.
/// \ingroup gui

#include <QGraphicsItem>

namespace rf {

/// \brief Rectangle on the sheet. It is moved by dragging (snaps to the grid) and resized by its bottom right corner.
class SheetItem : public QGraphicsItem {
public:
    /// \param rect  Place on the sheet, kept up to date by the item; must outlive it.
    explicit SheetItem(QRectF& rect);

    QRectF boundingRect() const override;

protected:
    /// \brief The size the item takes when the user drags its corner to `wanted` (not snapped).
    virtual QSizeF sizeFor(const QSizeF& wanted) const = 0;

    QRectF frame() const { return {QPointF(0, 0), rect_.size()}; }  ///< In item coordinates.
    void setSize(const QSizeF& size);
    /// \brief Draws the outline and the resize handle of a selected item.
    void paintSelection(QPainter* painter) const;
    static qreal snap(qreal v);  ///< To the grid of the sheet.

    QVariant itemChange(GraphicsItemChange change, const QVariant& value) override;
    void mousePressEvent(QGraphicsSceneMouseEvent* event) override;
    void mouseMoveEvent(QGraphicsSceneMouseEvent* event) override;
    void mouseReleaseEvent(QGraphicsSceneMouseEvent* event) override;
    void hoverMoveEvent(QGraphicsSceneHoverEvent* event) override;

private:
    bool onHandle(const QPointF& position) const;

    QRectF& rect_;
    bool resizing_ = false;
};

}  // namespace rf
