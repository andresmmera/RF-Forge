#pragma once
/// \file SmithChart.h
/// Smith chart (normalised to 50 ohm) for reflection coefficients S11 / S22.
/// Hover a curve to read frequency, reflection coefficient and impedance.

#include <vector>

#include <QColor>
#include <QPointF>
#include <QVector>

#include "dsp/TwoPort.h"
#include "gui/PlotCanvas.h"

namespace rf {

/// \brief Smith chart widget for reflection coefficients.
class SmithChart : public PlotCanvas {
    Q_OBJECT
public:
    /// \brief One curve on the Smith chart (frequency and reflection coefficient).
    struct Curve {
        QString label;
        QColor color;
        std::vector<double> freqHz;
        std::vector<Complex> gamma;  ///< Reflection coefficient at each frequency.
    };

    explicit SmithChart(QWidget* parent = nullptr);
    void setCurves(const QVector<Curve>& curves);

protected:
    void paintPlot(QPainter& painter) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void leaveEvent(QEvent* event) override;

private:
    QPointF toPixel(Complex gamma) const;
    QRectF chartRect() const;

    QVector<Curve> curves_;
    QPoint cursor_{-1, -1};
};

}  // namespace rf
