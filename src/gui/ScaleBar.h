#pragma once
/// \file ScaleBar.h
/// \brief Scale controls of one plot: automatic or fixed Y axis, start / stop frequency.
/// \ingroup gui

#include <QWidget>

class QCheckBox;
class QDoubleSpinBox;

namespace rf {

class SpectrumPlot;

/// \brief Row of controls bound to the axes of one SpectrumPlot (follows wheel zoom too).
class ScaleBar : public QWidget {
    Q_OBJECT
public:
    explicit ScaleBar(SpectrumPlot* plot, QWidget* parent = nullptr);

private:
    void refresh();  ///< Shows what the plot currently displays.
    void editFrequency(bool startEdited);

    SpectrumPlot* plot_;
    QCheckBox* auto_;
    QDoubleSpinBox* top_;
    QDoubleSpinBox* range_;
    QDoubleSpinBox* start_;
    QDoubleSpinBox* stop_;
};

}  // namespace rf
