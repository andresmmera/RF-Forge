#pragma once
/// \file SweepWindow.h
/// \brief Window of the parameter sweep: one parameter of a block against a measured quantity.
/// \ingroup gui
///
/// Top-level window of the open cell. The set-up is stored in the cell (Project::Cell::sweep); the results are not.

#include <functional>

#include <QWidget>

#include "core/ParameterSweep.h"
#include "core/Project.h"

class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QPushButton;
class QSpinBox;

namespace rf {

class SpectrumPlot;

/// \brief Set-up, Run button and plot of a parameter sweep.
class SweepWindow : public QWidget {
    Q_OBJECT
public:
    SweepWindow();

    /// \brief Shows the set-up of a cell (nullptr: none). Call it again after every edit of the cell;
    /// the results are kept as long as the cell is the same.
    void setCell(Project::Cell* cell);
    /// FFT size for the channel measurements.
    void setFftSize(std::size_t size) { fftSize_ = size; }
    SpectrumPlot* plot() const { return plot_; }

public slots:
    void run();

private:
    void fillParameters();
    void suggestRange();
    void store();
    void draw();
    const Parameter* parameter() const;

    Project::Cell* cell_ = nullptr;
    QString cellName_;  ///< To notice another cell at the same address.
    std::size_t fftSize_ = 8192;
    SweepResult result_;
    QString axisTitle_, axisUnit_;  ///< Of the parameter swept in result_.

    QComboBox *block_, *parameter_, *quantity_;
    QDoubleSpinBox *start_, *stop_;
    QSpinBox* points_;
    QPushButton* run_;
    QLabel* message_;
    SpectrumPlot* plot_;
};

}  // namespace rf
