#pragma once
/// \file SParamView.h
/// Network-analyzer display: S11 / S21 / S12 / S22 as magnitude (dB), phase
/// (degrees) or Smith chart, with markers on the rectangular plots. See
/// InstrumentDisplay for the trace list, scale and markers.

#include <vector>

#include "core/NetworkAnalysis.h"
#include "gui/InstrumentDisplay.h"

class QComboBox;
class QStackedWidget;

namespace rf {

class SmithChart;

/// \brief Network analyzer display: magnitude, phase or Smith chart.
class SParamView : public InstrumentDisplay {
    Q_OBJECT
public:
    /// The sweep of one analyzer, offered to this display.
    struct Source {
        SParamSweep sweep;
        bool shownByDefault = false;  ///< The analyzer selects this display (then S11 and S21 are shown).
    };

    SParamView();

    void setSources(const std::vector<Source>& sources);
    QJsonObject state() const override;
    void setState(const QJsonObject& state) override;
    PlotCanvas* visiblePlot() const override;

private:
    void rebuild() override;

    std::vector<Source> sources_;
    QComboBox* display_;
    QStackedWidget* stack_;
    SmithChart* smith_;
    bool phase_ = false;                ///< The plot's axis is in degrees.
    SpectrumPlot::YScale otherScale_;   ///< Scale of the quantity (magnitude / phase) not on the plot now.
};

}  // namespace rf
