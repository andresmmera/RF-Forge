#pragma once
/// \file SParamView.h
/// Network-analyzer display: S11 / S21 / S12 / S22 as magnitude (dB), phase
/// (degrees) or Smith chart, with markers on the rectangular plots.

#include <vector>

#include <QWidget>

#include "core/NetworkAnalysis.h"

class QCheckBox;
class QComboBox;
class QStackedWidget;

namespace rf {

class MarkerPanel;
class SmithChart;
class SpectrumPlot;

/// \brief Network analyzer display: magnitude, phase or Smith chart.
class SParamView : public QWidget {
    Q_OBJECT
public:
    explicit SParamView(QWidget* parent = nullptr);

    /// Shows the sweeps (replaces the previous ones). Markers are kept.
    void setSweeps(const std::vector<SParamSweep>& sweeps);

private:
    void rebuild();

    std::vector<SParamSweep> sweeps_;
    QComboBox* display_;
    QCheckBox* parameterBoxes_[4];  ///< S11, S21, S12, S22
    QStackedWidget* stack_;
    SpectrumPlot* plot_;
    SmithChart* smith_;
    MarkerPanel* markers_;
};

}  // namespace rf
