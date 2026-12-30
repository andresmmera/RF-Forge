#pragma once
/// \file PlotCanvas.h
/// \brief Base of the plot widgets: the same drawing code serves the widget and a graph on the sheet.
/// \ingroup gui

#include <QPainter>
#include <QWidget>

namespace rf {

/// \brief A plot that can also be drawn, at any size, on a schematic sheet.
class PlotCanvas : public QWidget {
public:
    using QWidget::QWidget;

    /// \brief Draws the plot in (0, 0, size) in the colours of a sheet of paper, without the hover
    /// cursor and with the readings that the widget shows in other ways.
    void paintOnSheet(QPainter& painter, const QSize& size) {
        sheetSize_ = size;
        painter.save();
        paintPlot(painter);
        painter.restore();
        sheetSize_ = QSize();
    }

protected:
    virtual void paintPlot(QPainter& painter) = 0;
    void paintEvent(QPaintEvent*) override {
        QPainter painter(this);
        paintPlot(painter);
    }

    // Use these in paintPlot() instead of the widget's size and palette.
    bool onSheet() const { return sheetSize_.isValid(); }
    QSize canvasSize() const { return onSheet() ? sheetSize_ : size(); }
    QColor canvasColor(QPalette::ColorRole role) const {
        if (!onSheet()) return palette().color(role);
        if (role == QPalette::Text) return Qt::black;
        return role == QPalette::PlaceholderText ? QColor("#777") : QColor(Qt::white);
    }

private:
    QSize sheetSize_;  ///< Valid while drawing on a sheet.
};

}  // namespace rf
