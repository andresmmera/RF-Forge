#pragma once
/// \file SpectrumDisplay.h
/// \brief One spectrum-analyzer window: scope traces or constellation, markers and channel measurements.
/// \ingroup gui
///
/// Every Scope selects the display in which its trace appears by default ("Spectrum 1",
/// "Spectrum 2", ...); see InstrumentDisplay for the trace list, scale and markers.

#include <QVector>

#include "gui/ChannelPanel.h"
#include "gui/ConstellationPlot.h"
#include "gui/InstrumentDisplay.h"

class QComboBox;
class QStackedWidget;

namespace rf {

/// \brief One spectrum-analyzer window (see the file description).
class SpectrumDisplay : public InstrumentDisplay {
    Q_OBJECT
public:
    /// A scope trace offered to this display.
    struct Source {
        SpectrumPlot::Trace trace;
        bool shownByDefault = false;  ///< The scope selects this display.
        QVector<ScopeMeasurement> measurements;  ///< Empty if the scope measures no channel.
        QVector<ConstellationPlot::Cloud> constellation;  ///< Empty if the scope measures no EVM.
    };

    /// \param rangeDb default vertical range.
    explicit SpectrumDisplay(double rangeDb);

    void setSources(const QVector<Source>& sources);
    QJsonObject state() const override;
    void setState(const QJsonObject& state) override;
    PlotCanvas* visiblePlot() const override;

private:
    void rebuild() override;

    QVector<Source> sources_;
    ChannelPanel* channels_;
    QComboBox* view_;
    QStackedWidget* stack_;
    ConstellationPlot* constellation_;
};

}  // namespace rf
