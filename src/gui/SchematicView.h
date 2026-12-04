#pragma once
/// \file SchematicView.h
/// \brief The view that shows a schematic scene: Ctrl+wheel zooms, plain wheel scrolls.
/// \ingroup gui

#include <QGraphicsView>

namespace rf {

/// \brief Graphics view with Ctrl+wheel zoom.
class SchematicView : public QGraphicsView {
    Q_OBJECT
public:
    explicit SchematicView(QWidget* parent = nullptr);

    /// \brief Zooms so that `area` (scene coordinates) fills the view, never magnifying beyond 1:1.
    void fitArea(const QRectF& area);
    void zoomBy(double factor);

protected:
    void wheelEvent(QWheelEvent* event) override;
};

}  // namespace rf
