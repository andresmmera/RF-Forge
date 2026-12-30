#pragma once
/// \file NoiseView.h
/// \brief Display of the noise figure analyzers: noise figure and gain, or noise temperature,
/// versus frequency. See InstrumentDisplay for the trace list, scale and markers.
/// \ingroup gui

#include <vector>

#include "core/NoiseAnalysis.h"
#include "gui/InstrumentDisplay.h"

class QComboBox;

namespace rf {

/// \brief Noise figure analyzer display.
class NoiseView : public InstrumentDisplay {
    Q_OBJECT
public:
    /// The sweep of one analyzer, offered to this display.
    struct Source {
        NoiseSweep sweep;
        bool shownByDefault = false;  ///< The analyzer selects this display.
    };

    NoiseView();

    void setSources(const std::vector<Source>& sources);
    QJsonObject state() const override;
    void setState(const QJsonObject& state) override;

private:
    void rebuild() override;

    std::vector<Source> sources_;
    QComboBox* quantity_;
    bool kelvin_ = false;              ///< The plot's axis is in kelvin.
    SpectrumPlot::YScale otherScale_;  ///< Scale of the quantity (dB / kelvin) not on the plot now.
};

}  // namespace rf
