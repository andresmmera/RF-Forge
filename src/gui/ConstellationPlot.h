#pragma once
/// \file ConstellationPlot.h
/// Constellation diagram: received points of one or more scopes over the ideal QAM points.

#include <vector>

#include <QColor>
#include <QVector>

#include "core/Signal.h"
#include "gui/PlotCanvas.h"

namespace rf {

/// \brief Constellation diagram widget.
class ConstellationPlot : public PlotCanvas {
    Q_OBJECT
public:
    /// \brief The points received by one scope.
    struct Cloud {
        QString label;
        QColor color;
        std::vector<Sample> points;
        int qamOrder = 4;
        double evm = 0.0;  ///< The cloud with the larger one is drawn behind the others.
    };

    explicit ConstellationPlot(QWidget* parent = nullptr);
    void setClouds(const QVector<Cloud>& clouds);
    const QVector<Cloud>& clouds() const { return clouds_; }

protected:
    void paintPlot(QPainter& painter) override;

private:
    QVector<Cloud> clouds_;
};

}  // namespace rf
